using System;
using System.Globalization;
using System.IO;
using System.IO.Ports;
using System.Linq;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using System.Threading.Tasks;

// One private, chronological journal per confirmed USB operation. Never append
// to a previous backup or put the journal in the image verification manifest.
internal class OperationLog : IDisposable
{
    public readonly string Folder;
    readonly FileStream file;
    readonly System.Diagnostics.Stopwatch clock = System.Diagnostics.Stopwatch.StartNew();
    Task pending;
    volatile Exception failure;

    public static void CreateFolder(string folder)
    {
        if (Directory.Exists(folder)) throw new IOException("Destination already exists.");
        Directory.CreateDirectory(folder);
    }

    public OperationLog(string folder)
    {
        CreateFolder(folder);
        Folder = folder;
        string path = Path.Combine(folder, "operation.log");
        file = new FileStream(path, FileMode.CreateNew, FileAccess.Write, FileShare.Read);
        Console.WriteLine("Operation log: " + path);
    }

    protected virtual void Append(string line)
    {
        byte[] bytes = System.Text.Encoding.UTF8.GetBytes(line + Environment.NewLine);
        file.Write(bytes, 0, bytes.Length);
        file.Flush(true);
    }

    public void Write(string message)
    {
        if (failure != null) return;
        try
        {
            string line = string.Format(CultureInfo.InvariantCulture,
                "{0:yyyy-MM-ddTHH:mm:ss.fffZ} +{1}ms {2}", DateTime.UtcNow, clock.ElapsedMilliseconds,
                message.Replace(Folder, "<backup>").Replace('\r', ' ').Replace('\n', ' '));
            // Serialize the few stage events off the USB thread. Never wait for
            // disk I/O between programming, a failure and automatic recovery.
            Action append = () => {
                if (failure != null) return;
                try { Append(line); }
                catch (Exception ex) { failure = ex; }
            };
            pending = pending == null ? Task.Factory.StartNew(append) : pending.ContinueWith(t => append());
        }
        catch (Exception ex) { failure = ex; }
    }

    void Drain()
    {
        try { if (pending != null) pending.Wait(); }
        catch (Exception ex) { failure = ex; }
    }

    // Only before opening USB and before the first programming command.
    public void RequireSaved()
    {
        Drain();
        if (failure != null) throw new IOException("Cannot save operation.log. " + failure.Message, failure);
    }

    public void Dispose()
    {
        // A late log failure must not alter a verified result or start a retry.
        Drain();
        try { file.Dispose(); }
        catch (Exception ex) { failure = ex; }
        if (failure != null)
            Console.Error.WriteLine("WARNING: operation.log is incomplete. Save the console result. " + failure.Message);
    }
}

internal sealed class Image
{
    // SHA-256 of the FF-padded 8192-byte stock stk500boot_v2_mega2560.hex
    // boot section from Arduino AVR Boards 1.8.8. See tests/v05/recovery.py.
    const string Stock = "fdef04c5b772b0b4cc6e8919f90036ae88217cf3f0c17c399ef09fa8742db711";
    public readonly byte[] Flash, Eeprom;
    readonly byte highFuse, locks;

    public Image(byte[] flash, byte[] eeprom, byte fuse, byte lockBits)
    {
        if (flash.Length != Mega.FlashSize || eeprom.Length != Mega.EepromSize)
            throw new InvalidDataException("Unexpected flash or EEPROM length.");
        Flash = flash;
        Eeprom = eeprom;
        highFuse = fuse;
        locks = lockBits;
    }

    public static string Hash(byte[] data)
    {
        using (var sha = SHA256.Create())
            return BitConverter.ToString(sha.ComputeHash(data)).Replace("-", "").ToLowerInvariant();
    }

    public bool Matches(Image other)
    {
        return highFuse == other.highFuse && locks == other.locks &&
            Flash.SequenceEqual(other.Flash) && Eeprom.SequenceEqual(other.Eeprom);
    }

    public void RequireStockConfiguration()
    {
        if (Hash(Flash.Skip(Mega.BootStart).ToArray()) != Stock)
            throw new InvalidDataException("Unrecognized bootloader. Treat the EEPROM dump as unconfirmed.");
        if (highFuse != 0xd8 || (locks & 0x3f) != 0x0f)
            throw new InvalidDataException("This board does not have the expected Mega boot configuration.");
    }

    public void RequireRestorable()
    {
        RequireStockConfiguration();
        if (Flash.Take(Mega.BootStart).All(b => b == Flash[0]))
            throw new InvalidDataException("Uniform application data. Check the board and read path.");
    }

    public void Describe()
    {
        Console.WriteLine("Flash   262144 bytes   SHA-256 " + Hash(Flash));
        Console.WriteLine("EEPROM    4096 bytes   SHA-256 " + Hash(Eeprom));
        if (Eeprom.All(b => b == Eeprom[0]))
            Console.WriteLine("EEPROM is uniform (0x{0:X2}). It may be unused. Check before relying on it.", Eeprom[0]);
    }

    string[] Manifest()
    {
        return new[] {
            "WindBridge-Mega-backup-v1 ATmega2560 1E9801",
            "HighFuse " + highFuse.ToString("X2") + " Lock " + locks.ToString("X2"),
            Hash(Flash) + "  flash.bin", Hash(Eeprom) + "  eeprom.bin"
        };
    }

    static byte[] ReadFile(string folder, string name, int size)
    {
        string file = Path.Combine(folder, name);
        if (new FileInfo(file).Length != size)
            throw new InvalidDataException("Wrong file size for " + name);
        return File.ReadAllBytes(file);
    }

    public static Image Load(string folder)
    {
        string path = Path.Combine(folder, "manifest.txt");
        if (new FileInfo(path).Length > 1024) throw new InvalidDataException("Invalid manifest.");
        string[] lines = File.ReadAllLines(path);
        if (lines.Length != 4 || !Regex.IsMatch(lines[1], "^HighFuse [0-9A-F]{2} Lock [0-9A-F]{2}$"))
            throw new InvalidDataException("Invalid backup header.");
        // Target the .NET Framework char-array overloads even on newer Mono.
        var fields = lines[1].Split(new[] { ' ' });
        var result = new Image(ReadFile(folder, "flash.bin", Mega.FlashSize),
            ReadFile(folder, "eeprom.bin", Mega.EepromSize),
            Convert.ToByte(fields[1], 16), Convert.ToByte(fields[3], 16));
        if (!lines.SequenceEqual(result.Manifest()))
            throw new InvalidDataException("Wrong board format or file checksum. Keep the backup unchanged.");
        return result;
    }

    static void SaveNew(string path, byte[] bytes)
    {
        using (var file = new FileStream(path, FileMode.CreateNew, FileAccess.Write, FileShare.None))
        {
            file.Write(bytes, 0, bytes.Length);
            file.Flush(true);
        }
    }

    public static Image Save(Mega device, string folder)
    {
        // A partial capture never has a manifest. Keep the first raw files for diagnosis.
        if (device.Log == null) OperationLog.CreateFolder(folder);
        else if (device.Log.Folder != folder) throw new IOException("Unexpected backup destination.");
        Console.WriteLine("Private backup: " + folder);
        Console.WriteLine("Reading full flash and EEPROM, pass 1 of 2...");
        device.Record("Backup pass 1/2 streaming full flash and EEPROM");
        Image first = device.Capture(false);
        SaveNew(Path.Combine(folder, "flash.bin"), first.Flash);
        SaveNew(Path.Combine(folder, "eeprom.bin"), first.Eeprom);
        device.Record("Saved flash.bin 262144 bytes SHA-256 " + Hash(first.Flash));
        device.Record("Saved eeprom.bin 4096 bytes SHA-256 " + Hash(first.Eeprom));
        Console.WriteLine("Checking all addresses, pass 2 of 2...");
        device.Record("Backup pass 2/2 independently addressed reads");
        Image second = device.Capture(true);
        if (!first.Matches(second))
            throw new InvalidDataException("Reads differ. Incomplete backup. Do not upload.");
        first.RequireRestorable();
        device.Record("Backup reads match. Stock bootloader and configuration verified. Checking manifest.txt and files");
        string manifest = string.Join(Environment.NewLine, first.Manifest()) + Environment.NewLine;
        SaveNew(Path.Combine(folder, "manifest.txt"), System.Text.Encoding.ASCII.GetBytes(manifest));
        Image onDisk = Load(folder);
        if (!first.Matches(onDisk))
            throw new IOException("Backup changed on disk.");
        onDisk.Describe();
        onDisk.RequireRestorable();
        device.Record("Backup verified on disk. Sizes, SHA-256 and both memories match the original capture");
        if (onDisk.Eeprom.All(b => b == onDisk.Eeprom[0]))
            device.Record("Warning: EEPROM is uniform and may be unused");
        if (device.Log != null) device.Log.RequireSaved();
        Console.WriteLine("Backup verified. Keep the entire folder and make a second private copy.");
        return onDisk;
    }
}

internal sealed class UploadFailure : IOException
{
    public readonly string Folder;
    public readonly Exception RecoveryError;
    public bool Restored { get { return RecoveryError == null; } }

    public UploadFailure(string folder, Exception failure, Exception recoveryError)
        : base(failure.Message, failure)
    {
        Folder = folder;
        RecoveryError = recoveryError;
    }
}

internal static class Recovery
{
    internal static string Root = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "WindBridge-Backups");
    internal static Func<string[]> Ports = () => SerialPort.GetPortNames();
    internal static Func<string, ILink> Connect = port => new UsbLink(port);

    static string Ask(string prompt)
    {
        Console.Write(prompt + " > ");
        string answer = (Console.ReadLine() ?? "").Trim();
        if (answer.Length == 0) throw new OperationCanceledException();
        return answer;
    }

    static string SelectBackup()
    {
        string[] folders = Directory.Exists(Root)
            ? Directory.GetDirectories(Root, "Mega2560-*").OrderByDescending(x => x).ToArray()
            : new string[0];
        for (int i = 0; i < folders.Length; i++)
            Console.WriteLine("{0}. {1}{2}", i + 1, Path.GetFileName(folders[i]),
                File.Exists(Path.Combine(folders[i], "manifest.txt")) ? "" : " (incomplete)");
        string choice = Ask("Enter the backup number or paste a private backup folder path").Trim(new[] { '"' });
        int index;
        if (int.TryParse(choice, out index))
        {
            if (index < 1 || index > folders.Length) throw new IOException("Unknown backup number.");
            return folders[index - 1];
        }
        if (!Path.IsPathRooted(choice) || !Directory.Exists(choice))
            throw new IOException("Enter a complete backup folder path.");
        return Path.GetFullPath(choice);
    }

    public static int Main(string[] args)
    {
        try
        {
            bool upload = args.Length == 2 && (args[0] == "upload" || args[0] == "test-upload")
                && (args[1] == "sketch" || args[1] == "listener");
            if (!upload && (args.Length != 1 || !new[] {"backup", "check", "restore"}.Contains(args[0])))
                throw new ArgumentException("Use Backup.cmd, Restore.cmd check, Restore.cmd or Upload.cmd.");
            Console.WriteLine("WindBridge | Mega 2560 | " + args[0].ToUpperInvariant());
            byte[] application = null;
            Image saved = null;
            if (upload)
            {
                // Keep the validated image in memory across the confirmation and backup.
                string path = Path.Combine("Build", args[1], "WindBridge05.ino.bin");
                application = File.ReadAllBytes(path);
                Mega.ValidateApplication(application);
                Console.WriteLine("Validated {0} application: {1} bytes.", args[1], application.Length);
                if (args[0] == "test-upload") return 0;
                Console.WriteLine("UPLOAD replaces the current sketch only after verifying a fresh backup.");
                Console.WriteLine("If programming or verification fails after writing starts, UPLOAD also");
                Console.WriteLine("authorizes one attempt to restore the previous firmware and EEPROM.");
            }
            Console.WriteLine("Private backup location: " + Root);
            if (args[0] == "restore" || args[0] == "check")
            {
                string folder = SelectBackup();
                Console.WriteLine("Selected: " + folder);
                saved = Image.Load(folder);
                saved.Describe();
                saved.RequireRestorable();
                Console.WriteLine("Backup files and stock bootloader verified.");
                if (args[0] == "check") return 0;
                Console.WriteLine("RESTORE REPLACES BOTH THE RUNNING PROGRAM AND EEPROM SETTINGS.");
                Console.WriteLine("Confirm the original board yourself. COM numbers and signatures are not unique IDs.");
            }

            Console.WriteLine("Opening USB resets the board and can restart its sketch.");
            Console.WriteLine("Use only an identified, isolated stock Mega 2560 on USB power.");
            Console.WriteLine("Close serial monitors. Enter a blank answer to cancel.");
            string[] ports = Ports();
            Console.WriteLine("All serial ports: " + string.Join(", ", ports));
            if (ports.Length == 0) throw new IOException("No COM ports. See Arduino/START.html.");
            string port = Ask("Mega USB port (example COM7)").ToUpperInvariant();
            if (!Regex.IsMatch(port, "^COM[1-9][0-9]{0,3}$") || !ports.Contains(port))
                throw new IOException("Select the Mega's current COM port.");
            string confirm = args[0].ToUpperInvariant() + " " + port;
            if (Ask("Type " + confirm) != confirm || !Ports().Contains(port))
                throw new OperationCanceledException();

            string label = upload ? "before-upload" : saved == null ? "original" : "before-restore";
            string dest = Path.Combine(Root, "Mega2560-" +
                DateTime.UtcNow.ToString("yyyyMMdd-HHmmss'Z'", CultureInfo.InvariantCulture) +
                "-" + label + "-" + port + "-" + Guid.NewGuid().ToString("N").Substring(0, 8));
            return Run(args[0], upload ? args[1] : null, port, dest, application, saved,
                () => Connect(port));
        }
        catch (OperationCanceledException)
        {
            Console.Error.WriteLine("Cancelled before opening USB.");
            return 2;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine("Stopped before opening USB. " + ex.Message);
            return 1;
        }
    }

    internal static int Run(string command, string profile, string port, string dest,
        byte[] application, Image saved, Func<ILink> connect)
    {
        Mega device = null;
        OperationLog log = null;
        int result = 1;
        try
        {
            log = new OperationLog(dest);
            log.Write("BEGIN " + command + " WindBridge v0.5 Mega 2560 port=" + port +
                (profile == null ? "" : " profile=" + profile));
            if (application != null)
                log.Write("Validated application " + application.Length + " bytes SHA-256 " + Image.Hash(application));
            if (saved != null)
            {
                log.Write("Selected restore image flash SHA-256 " + Image.Hash(saved.Flash));
                log.Write("Selected restore image EEPROM SHA-256 " + Image.Hash(saved.Eeprom));
            }
            log.Write("Opening USB at 115200 baud and checking bootloader");
            log.RequireSaved();
            Console.WriteLine("Keep USB connected. Each full read can take a minute.");
            using (var link = connect())
            {
                device = new Mega(link, log);
                if (command == "upload")
                {
                    device.BackupAndUpload(dest, application);
                    Console.WriteLine("Upload verified on the Mega 2560. Backup: " + dest);
                    if (!device.LeaveAfterVerification()) return result = 5;
                }
                else
                {
                    Image current = Image.Save(device, dest);
                    if (saved != null)
                    {
                        log.Write("Manual restore starting from selected backup");
                        Console.WriteLine("Checking the target and restoring. Do not interrupt power.");
                        device.Restore(current, saved);
                        log.Write("Restore verified. Flash and EEPROM match selected backup");
                        Console.WriteLine("Restore verified. All flash and EEPROM bytes match.");
                    }
                    if (!device.LeaveAfterVerification()) return result = 1;
                }
            }
            return result = 0;
        }
        catch (UploadFailure ex)
        {
            Console.Error.WriteLine("Upload failed. " + ex.Message);
            Console.Error.WriteLine("Keep this backup folder: " + ex.Folder);
            if (ex.Restored)
            {
                log.Write("Upload failed. Previous firmware and EEPROM restored and verified");
                Console.Error.WriteLine("Previous firmware and EEPROM restored and verified.");
                return result = 3;
            }
            log.Write("Restore unconfirmed. " + ex.RecoveryError.GetType().Name + " " + ex.RecoveryError.Message);
            Console.Error.WriteLine("Automatic restore unconfirmed. " + ex.RecoveryError.Message);
            Console.Error.WriteLine("Keep the board isolated. Check this backup with Restore.cmd check.");
            Console.Error.WriteLine("Confirm the original board and resolve the fault before using Restore.cmd.");
            return result = 4;
        }
        catch (Exception ex)
        {
            string state = device != null && device.WriteStarted
                ? "Programming not confirmed. Keep the board isolated and preserve all backups."
                : "No memory writes requested. Do not upload until you have a verified backup.";
            if (log != null) log.Write("Stopped. " + ex.GetType().Name + " " + ex.Message + " " + state);
            Console.Error.WriteLine("Stopped: " + ex.Message);
            Console.Error.WriteLine(state);
            return result = 1;
        }
        finally
        {
            if (log != null)
            {
                log.Write("END exit=" + result);
                log.Dispose();
            }
        }
    }
}
