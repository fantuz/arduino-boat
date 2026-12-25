using System;
using System.IO;
using System.Linq;

// Compile together with the Windows utility and SimulatedMega.cs, selecting
// RecoveryTests as the entry point. The boot fixture never goes to hardware.
internal static class RecoveryTests
{
    static void Check(bool condition, string message)
    {
        if (!condition) throw new Exception(message);
    }

    static void ExpectStop(string reason, Action action)
    {
        try { action(); }
        catch (IOException) { return; }
        catch (InvalidDataException) { return; }
        throw new Exception("Expected refusal: " + reason);
    }

    static void Match(SimulatedMega board, Image saved)
    {
        Check(board.Flash.SequenceEqual(saved.Flash), "Flash mismatch");
        Check(board.Eeprom.SequenceEqual(saved.Eeprom), "EEPROM mismatch");
    }

    static SimulatedMega Fixture(byte[] boot)
    {
        var board = new SimulatedMega();
        boot.CopyTo(board.Flash, 0x3e000);
        board.Flash[0] = 0x0c;
        board.Flash[1] = 0x94;
        for (int i = 0x36000; i < 0x3c000; ++i) board.Flash[i] = 0xff;
        return board;
    }

    static void RoundTrip(byte[] boot, bool blankEeprom)
    {
        var board = Fixture(boot);
        if (blankEeprom)
            for (int i = 0; i < board.Eeprom.Length; ++i) board.Eeprom[i] = 0xff;
        var reader = new Mega(board);
        Image saved = reader.Capture(false);
        saved.RequireRestorable();
        Match(board, saved);
        Match(board, reader.Capture(true));
        reader.Leave();
        Check(board.FlashWrites == 0 && board.EepromWrites == 0, "Backup modified the board");

        // An unchanged first page still has to be programmed to advance the
        // erase cursor. Change data above 128 KiB and in erased padding.
        board.Flash[0x20123] ^= 0xff;
        board.Flash[0x3bfff] = 0;
        foreach (int offset in new[] { 0, 7, 8, 31, 32, 127, 128, 255, 256, 2048, 4095 })
            board.Eeprom[offset] ^= 0xff;
        board.Reset();
        var writer = new Mega(board);
        writer.Restore(writer.Capture(true), saved);
        Match(board, saved);
        Check(board.FlashWrites == 0x3c000 / 256, "Unexpected flash write range");
        Check(board.EepromWrites > 0, "EEPROM changes were ignored");
        int count = board.EepromWrites;
        writer.Restore(writer.Capture(false), saved);
        Check(board.FlashWrites == 0x3c000 / 256 && board.EepromWrites == count,
            "Unchanged data caused more writes");
        writer.Leave();
    }

    static void Refusals(byte[] boot)
    {
        var board = Fixture(boot);
        var mega = new Mega(board);
        Image saved = mega.Capture(true);
        board.Flash[0x3c000] ^= 1;
        ExpectStop("upper application differs", () => mega.Restore(mega.Capture(false), saved));
        board.Flash[0x3c000] ^= 1;
        board.Flash[0x3e000] ^= 1;
        ExpectStop("unknown bootloader", () => mega.Capture(true).RequireRestorable());
        board.Flash[0x3e000] ^= 1;
        board.HighFuse = 0xd9;
        ExpectStop("wrong boot fuse", () => new Mega(board).Capture(true).RequireRestorable());
        board.HighFuse = 0xd8;
        board.LockBits = 0xcc;
        ExpectStop("protected memory", () => new Mega(board));
        board.LockBits = 0xcf;
        board.Signature[2] ^= 1;
        ExpectStop("wrong processor", () => new Mega(board));
        board.Signature[2] ^= 1;
        board.CorruptChecksum = true;
        ExpectStop("broken frame", () => new Mega(board));
        Check(board.FlashWrites == 0 && board.EepromWrites == 0, "Unsafe write after refusal");

        board.CorruptChecksum = false;
        board.CorruptFlashWrite = true;
        board.Flash[100] ^= 1;
        board.Eeprom[0] ^= 1;
        board.Reset();
        var writer = new Mega(board);
        ExpectStop("bad flash read-back", () => writer.Restore(writer.Capture(true), saved));
        Check(board.FlashWrites > 0 && board.EepromWrites == 0, "Flash must verify before EEPROM");

        board = Fixture(boot);
        board.Eeprom[4095] ^= 1;
        board.CorruptEepromWrite = true;
        var eeWriter = new Mega(board);
        ExpectStop("bad EEPROM read-back", () => eeWriter.Restore(eeWriter.Capture(true), saved));
        Check(board.FlashWrites == 0 && board.EepromWrites == 1, "Unexpected EEPROM-only restore scope");
    }

    static void BackupFiles(byte[] boot, string folder)
    {
        var board = Fixture(boot);
        var device = new Mega(board);
        Image.Save(device, folder);
        Match(board, Image.Load(folder));
        ExpectStop("existing folder", () => Image.Save(device, folder));
        Check(board.FlashWrites == 0 && board.EepromWrites == 0, "Backup issued a write");
        var input = Console.In;
        try
        {
            Console.SetIn(new StringReader(folder + Environment.NewLine));
            Check(Recovery.Main(new[] { "check" }) == 0, "File-only check failed");
        }
        finally { Console.SetIn(input); }

        string ee = Path.Combine(folder, "eeprom.bin");
        byte[] changed = File.ReadAllBytes(ee);
        changed[4095] ^= 1;
        File.WriteAllBytes(ee, changed);
        ExpectStop("modified EEPROM", () => Image.Load(folder));
        File.WriteAllBytes(ee, board.Eeprom);
        string manifest = Path.Combine(folder, "manifest.txt");
        string[] lines = File.ReadAllLines(manifest);
        File.WriteAllLines(manifest, new[] { "Other board", lines[1], lines[2], lines[3] });
        ExpectStop("wrong board", () => Image.Load(folder));
        File.WriteAllLines(manifest, lines);
        File.WriteAllBytes(Path.Combine(folder, "flash.bin"), new byte[2048]);
        ExpectStop("short flash", () => Image.Load(folder));
        board.UnstableEeprom = true;
        ExpectStop("reads differ", () => Image.Save(device, folder + "-partial"));
        Check(!File.Exists(Path.Combine(folder + "-partial", "manifest.txt")), "Incomplete capture accepted");
    }

    static void UploadGate(byte[] boot, string root)
    {
        var board = Fixture(boot);
        var application = new byte[322]; // Two pages with an erased tail.
        application[0] = 0x0c;
        application[1] = 0x94;
        for (int attempt = 1; attempt <= 2; ++attempt)
        {
            board.Reset();
            board.Eeprom[4095] ^= 1; // Settings changed between uploads.
            application[321] = (byte)attempt;
            var before = (byte[])board.Flash.Clone();
            var settings = (byte[])board.Eeprom.Clone();
            string folder = Path.Combine(root, "before upload " + attempt);
            bool verified = false;
            board.BeforeFirstFlashWrite = () => {
                var disk = Image.Load(folder);
                disk.RequireRestorable();
                Match(board, disk);
                verified = true;
            };
            new Mega(board).BackupAndUpload(folder, application);
            Check(board.Resets == attempt, "Unexpected reset during successful upload");
            Check(verified, "Missing fresh backup before first flash command");
            var original = Image.Load(folder);
            Check(original.Flash.SequenceEqual(before) && original.Eeprom.SequenceEqual(settings),
                "Backup did not preserve pre-upload data");
            application.CopyTo(before, 0);
            for (int i = application.Length; i < 512; ++i) before[i] = 0xff;
            Check(board.Flash.SequenceEqual(before), "Wrong application, page padding or untouched flash");
            Check(board.EepromWrites == 0 && board.Eeprom.SequenceEqual(settings), "Upload changed EEPROM");
        }

        // A previous verified backup must never authorize a later upload.
        board.Reset();
        board.BeforeFirstFlashWrite = () => { throw new Exception("Write attempted after backup failure"); };
        application[321] = 3;
        int writes = board.FlashWrites, resets = board.Resets;
        string prior = Path.Combine(root, "before upload 2");
        ExpectStop("reused backup", () => new Mega(board).BackupAndUpload(prior, application));
        string occupied = Path.Combine(root, "occupied");
        File.WriteAllText(occupied, "not a directory");
        ExpectStop("unsavable destination", () => new Mega(board).BackupAndUpload(occupied, application));
        string partial = Path.Combine(root, "partial");
        board.UnstableEeprom = true;
        ExpectStop("different EEPROM reads", () => new Mega(board).BackupAndUpload(partial, application));
        Check(!File.Exists(Path.Combine(partial, "manifest.txt")), "Partial backup has a manifest");
        board.UnstableEeprom = false;
        string corrupted = Path.Combine(root, "disk corruption");
        board.DuringSecondRead = () => {
            string file = Path.Combine(corrupted, "eeprom.bin");
            byte[] data = File.ReadAllBytes(file);
            data[4095] ^= 1;
            File.WriteAllBytes(file, data);
        };
        ExpectStop("on-disk mismatch", () => new Mega(board).BackupAndUpload(corrupted, application));
        board.DuringSecondRead = null;
        board.Flash[Mega.BootStart] ^= 1;
        ExpectStop("unsupported loader", () => new Mega(board).BackupAndUpload(prior + "-old", application));
        board.Flash[Mega.BootStart] ^= 1;
        var oversized = new byte[Mega.EraseEnd + 2];
        application.CopyTo(oversized, 0);
        ExpectStop("unsafe flash range", () => new Mega(board).BackupAndUpload(prior + "-large", oversized));
        Check(board.FlashWrites == writes && board.EepromWrites == 0, "Backup refusal allowed a write");
        Check(board.Resets == resets, "Preflight failure triggered rollback");
    }

    static void LostReply() { throw new TimeoutException("Lost flash acknowledgement"); }

    static void UploadFault(byte[] boot, string root, string fault, Action<SimulatedMega, string> inject,
        bool restored = false, int flashWrites = 1, int eepromWrites = 0)
    {
        string folder = Path.Combine(root, fault);
        var board = Fixture(boot);
        var device = new Mega(board);
        Image original = device.Capture(false);
        var application = new byte[322]; // Failure on page one or verification after both.
        application[0] = 0x0c;
        application[1] = 0x94;
        board.AfterFirstFlashWrite = () => inject(board, folder);
        try { device.BackupAndUpload(folder, application); }
        catch (UploadFailure failure)
        {
            Check(failure.Restored == restored && failure.Folder == folder, fault + ": wrong outcome");
            Check(board.FlashWrites == flashWrites && board.EepromWrites == eepromWrites,
                fault + ": unsafe write count");
            Check(board.Resets <= 2 && board.Leaves == (restored ? 1 : 0), fault + ": unsafe retry or reboot");
            if (flashWrites > 1)
            {
                var disk = Image.Load(folder);
                Check(disk.Flash.SequenceEqual(original.Flash) && disk.Eeprom.SequenceEqual(original.Eeprom),
                    fault + ": lost original backup");
            }
            if (restored) Match(board, original);
            return;
        }
        throw new Exception("Failed upload reported success: " + fault);
    }

    static void Rollback(byte[] boot, string root)
    {
        UploadFault(boot, root, "lost reply", (b, f) => LostReply(), restored: true, flashWrites: 2);
        UploadFault(boot, root, "lost restart after recovery", (b, f) => {
            b.LoseLeaveReply = true;
            LostReply();
        }, restored: true, flashWrites: 2);
        UploadFault(boot, root, "bad readback", (b, f) => b.CorruptNextFlashRead = true,
            restored: true, flashWrites: 4);
        UploadFault(boot, root, "settings changed", (b, f) => { b.Eeprom[0] ^= 1; b.Eeprom[4095] ^= 1; },
            restored: true, flashWrites: 4, eepromWrites: 2);
        UploadFault(boot, root, "USB disconnected", (b, f) => { b.Disconnected = true; LostReply(); });
        UploadFault(boot, root, "ignored reset", (b, f) => { b.IgnoreReset = true; LostReply(); });
        UploadFault(boot, root, "changed target", (b, f) => { b.Signature[2] ^= 1; LostReply(); });
        UploadFault(boot, root, "unstable recovery reads", (b, f) => { b.UnstableEeprom = true; LostReply(); });
        UploadFault(boot, root, "unattempted page changed", (b, f) => { b.Flash[256] ^= 1; LostReply(); });
        UploadFault(boot, root, "damaged backup", (b, f) => {
            File.WriteAllBytes(Path.Combine(f, "flash.bin"), new byte[1]);
            LostReply();
        });
        // A replacement can pass every file checksum yet belong to a different session.
        UploadFault(boot, root, "substituted backup", (b, f) => {
            var other = Fixture(boot);
            other.Eeprom[77] ^= 1;
            Image.Save(new Mega(other), f + "-other");
            foreach (string name in new[] { "eeprom.bin", "manifest.txt" })
                File.Copy(Path.Combine(f + "-other", name), Path.Combine(f, name), true);
            LostReply();
        });
        UploadFault(boot, root, "persistent flash failure", (b, f) => b.CorruptFlashWrite = true,
            flashWrites: 4);
        UploadFault(boot, root, "persistent EEPROM failure", (b, f) => {
            b.Eeprom[4095] ^= 1;
            b.CorruptEepromWrite = true;
        }, flashWrites: 4, eepromWrites: 1);
        UploadFault(boot, root, "final check failed", (b, f) => {
            b.DuringSecondRead = () => { if (b.FlashWrites > 1) b.Eeprom[4095] ^= 1; };
            LostReply();
        }, flashWrites: 2);
    }

    public static void Main(string[] args)
    {
        byte[] boot = File.ReadAllBytes(args[0]);
        Check(boot.Length == 8192, "Expected a stock 8 KiB boot fixture");
        RoundTrip(boot, false);
        RoundTrip(boot, true);
        Refusals(boot);
        BackupFiles(boot, Path.Combine(Path.GetDirectoryName(args[0]), "test backup"));
        UploadGate(boot, Path.Combine(Path.GetDirectoryName(args[0]), "uploads"));
        Rollback(boot, Path.Combine(Path.GetDirectoryName(args[0]), "rollback"));
        Console.WriteLine("Verified preflight refusals, single rollback, and recovery failure handling.");
        Console.WriteLine("Mega frame, backup, flash and EEPROM round trips and refusal tests passed.");
    }
}
