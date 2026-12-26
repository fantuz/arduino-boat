using System;
using System.Globalization;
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

    static string LoggedRun(SimulatedMega board, string folder, byte[] app, string profile,
        int expected, params string[] stages)
    {
        string command = app == null ? "backup" : "upload";
        int result = Recovery.Run(command, profile, "COM7", folder, app, null, () => board);
        Check(result == expected, folder + ": unexpected exit " + result);
        var lines = File.ReadAllLines(Path.Combine(folder, "operation.log"), new System.Text.UTF8Encoding(false, true));
        foreach (string line in lines)
        {
            DateTime stamp;
            Check(line.Length > 25 && line[24] == ' ' && DateTime.TryParseExact(line.Substring(0, 24),
                "yyyy-MM-dd'T'HH:mm:ss.fff'Z'", CultureInfo.InvariantCulture, DateTimeStyles.None, out stamp),
                "Invalid UTC log entry: " + line);
        }
        string log = string.Join("\n", lines);
        Check(lines.First().Contains("BEGIN " + command) && log.Contains("port=COM7") &&
            (app == null || log.Contains("profile=" + profile)), "Missing operation details");
        Check(lines.Last().Contains("END exit=" + expected) && lines.Count(s => s.Contains("END exit=")) == 1,
            "Missing or conflicting terminal result");
        int next = 0;
        foreach (string stage in new[] { "Backup pass 1", "Backup pass 2" }.Concat(stages))
        {
            int index = log.IndexOf(stage, next, StringComparison.Ordinal);
            Check(index >= 0, folder + ": missing or out-of-order " + stage);
            next = index + stage.Length;
        }
        return log;
    }

    static void OperationLogs(byte[] boot, string root)
    {
        var app = new byte[322];
        app[0] = 0x0c;
        app[1] = 0x94;
        string first = Path.Combine(root, "first upload");
        string path = Path.Combine(first, "operation.log");
        string success = LoggedRun(Fixture(boot), first, app, "sketch", 0,
            "Backup verified", "Upload flash", "Flash verified", "EEPROM verified");
        byte[] originalLog = File.ReadAllBytes(path);
        var saved = Image.Load(first);
        using (var sha = System.Security.Cryptography.SHA256.Create())
            foreach (var bytes in new[] { app, saved.Flash, saved.Eeprom })
                Check(success.Contains(BitConverter.ToString(sha.ComputeHash(bytes)).Replace("-", "").ToLowerInvariant()),
                    "Missing application or original memory hash");

        var board = Fixture(boot);
        board.UnstableEeprom = true;
        string partial = LoggedRun(board, Path.Combine(root, "partial"), app, "sketch", 1);
        Check(!partial.Contains("Backup verified") && !partial.Contains("Upload flash") &&
            board.FlashWrites == 0 && board.EepromWrites == 0, "Invalid backup was accepted");
        board = Fixture(boot);
        board.AfterFirstFlashWrite = LostReply;
        LoggedRun(board, Path.Combine(root, "recovered"), app, "listener", 3,
            "Backup verified", "Upload flash", "Upload failed", "Automatic restore", "Restore verified");
        Match(board, saved);
        board = Fixture(boot);
        board.AfterFirstFlashWrite = () => { board.Disconnected = true; LostReply(); };
        LoggedRun(board, Path.Combine(root, "disconnected"), app, "sketch", 4,
            "Upload flash", "Upload failed", "Automatic restore", "Restore unconfirmed");
        board = Fixture(boot);
        board.LoseLeaveReply = true;
        string restart = LoggedRun(board, Path.Combine(root, "restart"), app, "listener", 5,
            "Flash verified", "EEPROM verified", "Restart unconfirmed");
        Check(!restart.Contains("Automatic restore") && board.Resets == 0, "Restart warning triggered recovery");
        LoggedRun(Fixture(boot), Path.Combine(root, "standalone"), null, null, 0, "Backup verified");
        board = Fixture(boot);
        board.Eeprom[4095] ^= 1;
        string manual = Path.Combine(root, "manual");
        Check(Recovery.Run("restore", null, "COM7", manual, null, saved, () => board) == 0,
            "Standalone restore failed");
        Match(board, saved);
        string history = File.ReadAllText(Path.Combine(manual, "operation.log"));
        Check(history.Contains("BEGIN restore") && history.Contains("Manual restore") &&
            history.Contains("EEPROM blocks acknowledged=1") && history.Contains("Restore verified"),
            "Missing manual restore details");
        bool connected = false;
        Check(Recovery.Run("upload", "sketch", "COM7", first, app, null, () => {
            connected = true;
            return board;
        }) == 1 && !connected, "Reused log folder or opened USB before log creation");
        Check(File.ReadAllBytes(path).SequenceEqual(originalLog), "Later operations changed an earlier log");
        File.Move(path, path + ".old");
        Check(saved.Matches(Image.Load(first)), "Missing log invalidated the backup");
        File.WriteAllText(path, "edited");
        Check(saved.Matches(Image.Load(first)), "Edited log invalidated the backup");
    }

    sealed class FailingLog : OperationLog
    {
        readonly string stage;
        public FailingLog(string folder, string failAt) : base(folder) { stage = failAt; }
        protected override void Append(string line)
        {
            if (line.Contains(stage)) throw new IOException("Simulated full disk");
            base.Append(line);
        }
    }

    static void LogFailures(byte[] boot, string root)
    {
        var app = new byte[256];
        app[0] = 0x0c;
        app[1] = 0x94;
        foreach (string stage in new[] { "Backup pass 2", "Flash verified", "Upload failed" })
        {
            var board = Fixture(boot);
            string folder = Path.Combine(root, stage);
            var console = Console.Error;
            var warnings = new StringWriter();
            try
            {
                Console.SetError(warnings);
                using (var log = new FailingLog(folder, stage))
                {
                    var device = new Mega(board, log);
                    if (stage == "Backup pass 2")
                    {
                        ExpectStop("backup log error", () => device.BackupAndUpload(folder, app));
                        Check(!device.WriteStarted, "Started programming after a backup log failure");
                    }
                    else if (stage == "Flash verified")
                    {
                        device.BackupAndUpload(folder, app);
                        Check(board.FlashWrites == 1 && board.Resets == 0, "Log failure triggered rollback");
                    }
                    else
                    {
                        board.AfterFirstFlashWrite = LostReply;
                        try { device.BackupAndUpload(folder, app); throw new Exception("Upload should fail"); }
                        catch (UploadFailure ex) { Check(ex.Restored, "Log failure suppressed recovery"); }
                        Match(board, Image.Load(folder));
                    }
                }
            }
            finally { Console.SetError(console); }
            Check(warnings.ToString().Contains("operation.log is incomplete"), "Lost log warning");
        }
    }

    static void MainFlows(byte[] boot, string root)
    {
        string previous = Directory.GetCurrentDirectory();
        TextReader previousInput = Console.In;
        string previousRoot = Recovery.Root;
        Func<string[]> previousPorts = Recovery.Ports;
        Func<string, ILink> previousConnect = Recovery.Connect;
        Directory.CreateDirectory(root);
        Directory.SetCurrentDirectory(root);
        try
        {
            foreach (string profile in new[] { "sketch", "listener" })
            {
                string build = Path.Combine("Build", profile);
                Directory.CreateDirectory(build);
                byte[] app = new byte[256];
                app[0] = 0x0c;
                app[1] = 0x94;
                app[255] = profile == "sketch" ? (byte)1 : (byte)2;
                File.WriteAllBytes(Path.Combine(build, "WindBridge05.ino.bin"), app);
            }
            Recovery.Root = Path.Combine(root, "backups");
            Recovery.Ports = () => new[] { "COM12" };
            SimulatedMega board = null;
            int connectCalls = 0;
            Recovery.Connect = port => {
                Check(port == "COM12" && board != null, "Wrong test port");
                ++connectCalls;
                board.Reset();
                return board;
            };
            Func<string, string, int> run = (profile, confirm) => {
                Console.SetIn(new StringReader("COM12\n" + confirm + "\n"));
                return Recovery.Main(new[] { "upload", profile });
            };

            board = Fixture(boot);
            Console.SetIn(new StringReader("COM12\nBACKUP COM7\n"));
            Check(Recovery.Main(new[] { "backup" }) == 2 && !Directory.Exists(Recovery.Root) &&
                  connectCalls == 0,
                "Cancelled standalone backup created files");
            board = Fixture(boot);
            Console.SetIn(new StringReader("COM12\nBACKUP COM12\n"));
            Check(Recovery.Main(new[] { "backup" }) == 0, "Interactive standalone backup failed");
            string original = Directory.GetDirectories(Recovery.Root, "Mega2560-*-original-COM12-*").Single();
            Image originalImage = Image.Load(original);

            board = Fixture(boot);
            board.Flash[100] ^= 0xff;
            board.Eeprom[4095] ^= 0xff;
            int beforeCancelledRestore = connectCalls;
            Console.SetIn(new StringReader(original + "\nCOM12\nRESTORE COM7\n"));
            Check(Recovery.Main(new[] { "restore" }) == 2 &&
                  Directory.GetDirectories(Recovery.Root, "Mega2560-*-before-restore-COM12-*").Length == 0 &&
                  connectCalls == beforeCancelledRestore,
                "Cancelled restore created a target backup");
            Console.SetIn(new StringReader(original + "\nCOM12\nRESTORE COM12\n"));
            Check(Recovery.Main(new[] { "restore" }) == 0, "Interactive restore failed");
            Match(board, originalImage);

            int beforeCancelledUpload = Directory.GetDirectories(Recovery.Root).Length;
            int beforeCancelledUploadConnect = connectCalls;
            board = Fixture(boot);
            Check(run("sketch", "UPLOAD COM7") == 2 &&
                  Directory.GetDirectories(Recovery.Root).Length == beforeCancelledUpload &&
                  connectCalls == beforeCancelledUploadConnect,
                "Cancellation created a backup or opened the board");
            board = Fixture(boot);
            Check(run("sketch", "UPLOAD COM12") == 0, "Interactive upload failed");
            board = Fixture(boot);
            board.AfterFirstFlashWrite = LostReply;
            Check(run("listener", "UPLOAD COM12") == 3, "Interactive recovery result lost");
            board = Fixture(boot);
            board.AfterFirstFlashWrite = () => { board.Disconnected = true; LostReply(); };
            Check(run("sketch", "UPLOAD COM12") == 4, "Interactive recovery refusal lost");
            board = Fixture(boot);
            board.LoseLeaveReply = true;
            Check(run("listener", "UPLOAD COM12") == 5, "Interactive restart warning lost");
            board = Fixture(boot);
            board.UnstableEeprom = true;
            Check(run("sketch", "UPLOAD COM12") == 1 && board.FlashWrites == 0,
                "Interactive backup failure allowed a write");

            string[] folders = Directory.GetDirectories(Recovery.Root, "Mega2560-*-before-upload-COM12-*");
            Check(folders.Length == 5, "Unexpected dated backup count");
            foreach (string folder in folders)
            {
                string log = File.ReadAllText(Path.Combine(folder, "operation.log"));
                Check(log.Contains("BEGIN upload") && log.Contains("port=COM12") &&
                      log.Contains("END exit="), "Interactive operation log is incomplete");
            }
        }
        finally
        {
            Console.SetIn(previousInput);
            Recovery.Root = previousRoot;
            Recovery.Ports = previousPorts;
            Recovery.Connect = previousConnect;
            Directory.SetCurrentDirectory(previous);
        }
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
        OperationLogs(boot, Path.Combine(Path.GetDirectoryName(args[0]), "operation logs"));
        LogFailures(boot, Path.Combine(Path.GetDirectoryName(args[0]), "storage failures"));
        MainFlows(boot, Path.Combine(Path.GetDirectoryName(args[0]), "main flows"));
        Console.WriteLine("Verified interactive port confirmation, dated folders and upload result routing.");
        Console.WriteLine("Verified operation logs for backups, uploads, restarts and recovery outcomes.");
        Console.WriteLine("Verified preflight refusals, single rollback, and recovery failure handling.");
        Console.WriteLine("Mega frame, backup, flash and EEPROM round trips and refusal tests passed.");
    }
}
