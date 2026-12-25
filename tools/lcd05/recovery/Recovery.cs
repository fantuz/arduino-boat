using System;
using System.Globalization;
using System.IO;
using System.IO.Ports;
using System.Linq;
using System.Security.Cryptography;
using System.Text.RegularExpressions;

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

    static string Hash(byte[] data)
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
        if (Directory.Exists(folder)) throw new IOException("Destination already exists.");
        Directory.CreateDirectory(folder);
        Console.WriteLine("Private backup: " + folder);
        Console.WriteLine("Reading full flash and EEPROM, pass 1 of 2...");
        Image first = device.Capture(false);
        SaveNew(Path.Combine(folder, "flash.bin"), first.Flash);
        SaveNew(Path.Combine(folder, "eeprom.bin"), first.Eeprom);
        Console.WriteLine("Checking all addresses, pass 2 of 2...");
        Image second = device.Capture(true);
        if (!first.Matches(second))
            throw new InvalidDataException("Reads differ. Incomplete backup. Do not upload.");
        first.RequireRestorable();
        string manifest = string.Join(Environment.NewLine, first.Manifest()) + Environment.NewLine;
        SaveNew(Path.Combine(folder, "manifest.txt"), System.Text.Encoding.ASCII.GetBytes(manifest));
        Image onDisk = Load(folder);
        if (!first.Matches(onDisk))
            throw new IOException("Backup changed on disk.");
        onDisk.Describe();
        onDisk.RequireRestorable();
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
    static readonly string Root = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "WindBridge-Backups");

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
            Console.WriteLine("{0}. {1}", i + 1, Path.GetFileName(folders[i]));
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
        Mega device = null;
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
            string[] ports = SerialPort.GetPortNames();
            Console.WriteLine("All serial ports: " + string.Join(", ", ports));
            if (ports.Length == 0) throw new IOException("No COM ports. See Arduino/START.html.");
            string port = Ask("Mega USB port (example COM7)").ToUpperInvariant();
            if (!Regex.IsMatch(port, "^COM[1-9][0-9]{0,3}$") || !ports.Contains(port))
                throw new IOException("Select the Mega's current COM port.");
            string confirm = args[0].ToUpperInvariant() + " " + port;
            if (Ask("Type " + confirm) != confirm || !SerialPort.GetPortNames().Contains(port))
                throw new OperationCanceledException();

            string label = upload ? "before-upload" : saved == null ? "original" : "before-restore";
            string dest = Path.Combine(Root, "Mega2560-" +
                DateTime.UtcNow.ToString("yyyyMMdd-HHmmss'Z'", CultureInfo.InvariantCulture) +
                "-" + label + "-" + port + "-" + Guid.NewGuid().ToString("N").Substring(0, 8));
            Directory.CreateDirectory(Root);
            Console.WriteLine("Keep USB connected. Each full read can take a minute.");
            using (var link = new UsbLink(port))
            {
                device = new Mega(link);
                if (upload)
                {
                    device.BackupAndUpload(dest, application);
                    Console.WriteLine("Upload verified on the Mega 2560. Backup: " + dest);
                    if (!device.LeaveAfterVerification()) return 5;
                }
                else
                {
                    Image current = Image.Save(device, dest);
                    if (saved != null)
                    {
                        Console.WriteLine("Checking the target and restoring. Do not interrupt power.");
                        device.Restore(current, saved);
                        Console.WriteLine("Restore verified. All flash and EEPROM bytes match.");
                    }
                    device.Leave();
                }
            }
            return 0;
        }
        catch (UploadFailure ex)
        {
            Console.Error.WriteLine("Upload failed. " + ex.Message);
            Console.Error.WriteLine("Keep this backup folder: " + ex.Folder);
            if (ex.Restored)
            {
                Console.Error.WriteLine("Previous firmware and EEPROM restored and verified.");
                return 3;
            }
            Console.Error.WriteLine("Automatic restore unconfirmed. " + ex.RecoveryError.Message);
            Console.Error.WriteLine("Keep the board isolated. Check this backup with Restore.cmd check.");
            Console.Error.WriteLine("Confirm the original board and resolve the fault before using Restore.cmd.");
            return 4;
        }
        catch (OperationCanceledException)
        {
            Console.Error.WriteLine("Cancelled before opening USB.");
            return 2;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine("Stopped: " + ex.Message);
            Console.Error.WriteLine(device != null && device.WriteStarted
                ? "Programming not confirmed. Keep the board isolated and preserve all backups."
                : "No memory writes requested. Do not upload until you have a verified backup.");
            return 1;
        }
    }
}
