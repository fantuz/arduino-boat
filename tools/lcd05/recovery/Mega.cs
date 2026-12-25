// Stock Arduino Mega 2560 USB bootloader only. See ArduinoCore-avr 1.8.8,
// bootloaders/stk500v2/stk500boot.c. No ISP, chip erase or configuration writes.
using System;
using System.IO;
using System.IO.Ports;
using System.Linq;
using System.Threading;

internal interface ILink : IDisposable
{
    void Reset();
    byte[] Exchange(byte[] frame);
}

internal sealed class UsbLink : ILink
{
    readonly SerialPort port;
    readonly System.Diagnostics.Stopwatch idle = new System.Diagnostics.Stopwatch();

    public UsbLink(string name)
    {
        port = new SerialPort(name, 115200, Parity.None, 8, StopBits.One);
        try
        {
            port.ReadTimeout = port.WriteTimeout = 2200;
            port.Open();
            Reset();
        }
        catch { port.Dispose(); throw; }
    }

    public void Reset()
    {
        // Never reopen a COM number after an error. It could be a different board.
        if (!port.IsOpen) throw new IOException("The original USB connection was lost.");
        port.DiscardOutBuffer();
        port.DiscardInBuffer();
        // Same reset pulse as AVRDUDE's wiring programmer.
        Thread.Sleep(50);
        port.DtrEnable = port.RtsEnable = true;
        Thread.Sleep(1);
        port.DtrEnable = port.RtsEnable = false;
        Thread.Sleep(120);
        port.DiscardInBuffer();
        idle.Restart();
    }

    void Read(byte[] buffer, int start, int end)
    {
        while (start < end)
        {
            int count = port.Read(buffer, start, end - start);
            if (count == 0) throw new EndOfStreamException();
            start += count;
        }
    }

    public byte[] Exchange(byte[] frame)
    {
        if (idle.ElapsedMilliseconds > 1500)
            throw new IOException("Serial session stalled. Restart with the board isolated.");
        port.Write(frame, 0, frame.Length);
        byte[] header = new byte[5];
        Read(header, 0, 5);
        int size = header[2] * 256 + header[3];
        if (size < 2 || size > 259) throw new IOException("Invalid response size.");
        byte[] reply = new byte[size + 6];
        header.CopyTo(reply, 0);
        Read(reply, 5, reply.Length);
        idle.Restart();
        return reply;
    }

    public void Dispose()
    {
        try { port.Dispose(); }
        catch (IOException ex)
        {
            // Unplugging USB can also fail the final flush. Preserve the upload result.
            Console.Error.WriteLine("USB close failed. " + ex.Message);
        }
    }
}

internal sealed class Mega
{
    readonly ILink link;
    internal readonly OperationLog Log;
    byte sequence = 1;
    public const int FlashSize = 262144, EepromSize = 4096;
    public const int BootStart = 0x3e000, EraseEnd = 0x3c000;
    public readonly byte HighFuse, Locks;
    public bool WriteStarted { get; private set; }
    int attemptedEnd;

    internal void Record(string message)
    {
        if (Log != null) Log.Write(message);
    }

    public Mega(ILink connection, OperationLog log = null)
    {
        link = connection;
        Log = log;
        byte[] name = Send(11, 1);
        if (name[2] != 8 || System.Text.Encoding.ASCII.GetString(name, 3, 8) != "AVRISP_2")
            throw new IOException("Unexpected bootloader sign-on.");
        Send(2, 0x10, 200, 100, 25, 32, 0, 0x53, 3, 0xac, 0x53, 0, 0);
        byte[] expected = { 0x1e, 0x98, 0x01 };
        for (byte i = 0; i < 3; ++i)
            if (Send(4, 0x1b, 4, 0x30, 0, i, 0)[2] != expected[i])
                throw new IOException("Expected ATmega2560 signature 1E9801.");
        HighFuse = Send(4, 0x18, 4, 0x58, 8, 0, 0)[2];
        Locks = Send(4, 0x1a, 4, 0x58, 0, 0, 0)[2];
        Record("Board AVRISP_2 signature=1E9801 highFuse=" + HighFuse.ToString("X2") + " locks=" + Locks.ToString("X2"));
        if ((Locks & 3) != 3 || (Locks & 0x08) == 0)
            throw new IOException("Memory protection detected. Stop and preserve the board.");
    }

    static byte Xor(byte[] data)
    {
        byte value = 0;
        foreach (byte b in data) value ^= b;
        return value;
    }

    byte[] Send(int expected, params byte[] payload)
    {
        byte[] frame = new byte[payload.Length + 6];
        frame[0] = 0x1b;
        frame[1] = sequence;
        frame[2] = (byte)(payload.Length >> 8);
        frame[3] = (byte)(payload.Length & 255);
        frame[4] = 0x0e;
        payload.CopyTo(frame, 5);
        frame[frame.Length - 1] = Xor(frame);
        byte[] reply = link.Exchange(frame);
        if (reply.Length != expected + 6 || reply[0] != 0x1b || reply[1] != sequence ||
            reply[2] * 256 + reply[3] != expected || reply[4] != 0x0e || Xor(reply) != 0 ||
            reply[5] != payload[0] || reply[6] != 0 || (expected >= 4 && payload[0] != 1 &&
            reply[reply.Length - 2] != 0))
            throw new IOException("Invalid bootloader response to command " + payload[0].ToString("X2"));
        sequence = unchecked((byte)(sequence + 1));
        byte[] data = new byte[expected];
        Array.Copy(reply, 5, data, 0, expected);
        return data;
    }

    void Load(int word)
    {
        Send(2, 6, 0, (byte)(word >> 16), (byte)((word >> 8) & 255), (byte)(word & 255));
    }

    byte[] Read(bool flash, bool indexed)
    {
        byte[] result = new byte[flash ? FlashSize : EepromSize];
        int size = flash ? 256 : (indexed ? 64 : 128);
        // LOAD_ADDRESS doubles its argument even for EEPROM. Start at zero
        // and stream bytes, then cross-check via independently addressed reads.
        if (!indexed) Load(0);
        for (int offset = 0; offset < result.Length; offset += size)
        {
            try
            {
                if (indexed) Load(offset / 2);
                byte[] reply = Send(size + 3, (byte)(flash ? 0x14 : 0x16),
                    (byte)(size >> 8), (byte)(size & 255), (byte)(flash ? 0x20 : 0xa0));
                Array.Copy(reply, 2, result, offset, size);
            }
            catch
            {
                Record((flash ? "Flash" : "EEPROM") + " read failed at byte 0x" + offset.ToString("X"));
                throw;
            }
        }
        return result;
    }

    void Verify(bool flash, byte[] expected, string failure)
    {
        byte[] actual = Read(flash, false);
        for (int i = 0; i < expected.Length; i++)
            if (actual[i] != expected[i])
                throw new IOException(failure + " First differing byte at 0x" + i.ToString("X") + ".");
        Record((flash ? "Flash" : "EEPROM") + " verified. All " + expected.Length +
            " bytes match SHA-256 " + Image.Hash(actual));
    }

    public Image Capture(bool indexed)
    {
        return new Image(Read(true, indexed), Read(false, indexed), HighFuse, Locks);
    }

    void Program(bool flash, byte[] data, int offset, int count)
    {
        // Flash uses word addresses. EEPROM writes divide the doubled
        // address by two in the bootloader, so pass a byte address here.
        Load(flash ? offset / 2 : offset);
        byte[] request = new byte[10 + count];
        request[0] = (byte)(flash ? 0x13 : 0x15);
        request[1] = (byte)(count >> 8);
        request[2] = (byte)(count & 255);
        Array.Copy(data, offset, request, 10, count);
        // A missing reply does not mean the page was left untouched.
        if (flash) attemptedEnd = offset + count;
        WriteStarted = true;
        try { Send(2, request); }
        catch
        {
            Record((flash ? "Flash" : "EEPROM") + " write unconfirmed at byte 0x" + offset.ToString("X") +
                " length=" + count);
            throw;
        }
    }

    public static void ValidateApplication(byte[] application)
    {
        // The Mega build starts with the absolute JMP at reset. Reject empty,
        // truncated, shifted or oversized images before opening a port.
        if (application.Length < 256 || application.Length > EraseEnd ||
            (application.Length & 1) != 0 || application[0] != 0x0c || application[1] != 0x94)
            throw new InvalidDataException("Expected a Mega sketch starting at zero and fitting below 0x3C000.");
    }

    public void BackupAndUpload(string folder, byte[] application)
    {
        ValidateApplication(application);
        // Keep this exact session open. An existing backup, failed read or
        // failed on-disk check must never authorize a flash operation.
        Image current = Image.Save(this, folder);
        byte[] expected = (byte[])current.Flash.Clone();
        application.CopyTo(expected, 0);
        for (int i = application.Length; i % 256 != 0; ++i) expected[i] = 0xff;

        Console.WriteLine("Programming the sketch and checking flash and EEPROM. Keep USB connected.");
        try
        {
            WriteFlash(current.Flash, expected, "Upload");
            Record("Checking EEPROM against the pre-upload backup");
            Verify(false, current.Eeprom, "EEPROM differs from the pre-upload backup.");
            Record("Upload verified. No restore required");
        }
        catch (Exception failure)
        {
            if (!WriteStarted) throw;
            Record("Upload failed. " + failure.GetType().Name + " " + failure.Message);
            Record("Automatic restore attempt 1/1. Rechecking this session's backup");
            Console.Error.WriteLine("Upload failed. Attempting one automatic restore. Keep USB connected.");
            Exception recoveryError = null;
            try { RollBack(folder, current); }
            catch (Exception error) { recoveryError = error; }
            throw new UploadFailure(folder, failure, recoveryError);
        }
    }

    void RollBack(string folder, Image original)
    {
        // Only the exact snapshot verified for this upload may authorize recovery.
        Image saved = Image.Load(folder);
        saved.RequireRestorable();
        if (!saved.Matches(original))
            throw new IOException("Backup changed since this upload started.");

        Record("Original backup reverified. Resetting the same USB connection for recovery read 1/2");
        link.Reset();
        var probe = new Mega(link, Log);
        Image first = probe.Capture(false);
        first.RequireStockConfiguration();
        if (probe.HighFuse != HighFuse || probe.Locks != Locks ||
            !first.Flash.Skip(attemptedEnd).SequenceEqual(saved.Flash.Skip(attemptedEnd)))
            throw new IOException("Board configuration or flash outside the attempted pages changed.");

        // The stock loader initializes both address and eraseAddress on reset.
        // SIGN_ON alone does not reset the erase cursor. Park the read cursor at
        // distinct boot bytes and require it to return to zero without a LOAD.
        const int count = 32;
        var start = first.Flash.Take(count).ToArray();
        int marker = BootStart;
        while (marker <= FlashSize - count && first.Flash.Skip(marker).Take(count).SequenceEqual(start))
            marker += count;
        if (marker > FlashSize - count) throw new IOException("No distinct reset marker.");
        probe.Load(marker / 2);
        link.Reset();
        var target = new Mega(link, Log);
        if (!target.Send(count + 3, 0x14, 0, count, 0x20).Skip(2).Take(count).SequenceEqual(start))
            throw new IOException("Could not confirm a bootloader reset. Check automatic reset wiring.");
        Record("Bootloader reset confirmed. Checking board stability with recovery read 2/2");
        Image second = target.Capture(true);
        if (!first.Matches(second))
            throw new IOException("Board contents changed between recovery reads.");

        // An interrupted page can leave the entire application blank. The saved
        // application must still be valid, even in that case.
        Console.WriteLine("Restoring the previous firmware and EEPROM. Keep USB connected.");
        Record("Recovery reads agree. Configuration, bootloader and unattempted pages match");
        target.RestoreContents(second, saved);
        Record("Final independent read of all flash and EEPROM");
        if (!target.Capture(true).Matches(saved))
            throw new IOException("Final recovery read differs from the original backup.");
        Record("Restore verified. Flash and EEPROM match the pre-upload backup");
        target.LeaveAfterVerification();
    }

    void WriteFlash(byte[] current, byte[] expected, string operation)
    {
        // The stock erase cursor advances independently of LOAD_ADDRESS
        // and stops 8 KiB short of the boot section. Never write either area.
        if (!current.Skip(EraseEnd).SequenceEqual(expected.Skip(EraseEnd)))
            throw new IOException("Upper application or boot bytes differ. USB programming is unsafe.");
        int last = EraseEnd - 1;
        while (last >= 0 && current[last] == expected[last]) --last;
        int pages = (last + 256) / 256;
        Record(operation + " flash pages=" + pages + " pageBytes=256" +
            (pages == 0 ? " unchanged, skipping writes" : " starting at 0x00000"));
        for (int offset = 0; offset <= last; offset += 256)
            Program(true, expected, offset, 256);
        Record("Flash pages acknowledged=" + pages + ". Verifying full flash");
        Verify(true, expected, "Flash verification failed. EEPROM was not written.");
    }

    public void Restore(Image current, Image saved)
    {
        current.RequireRestorable();
        saved.RequireRestorable();
        RestoreContents(current, saved);
    }

    void RestoreContents(Image current, Image saved)
    {
        WriteFlash(current.Flash, saved.Flash, "Restore");
        Record("Restoring changed EEPROM blocks");
        int blocks = 0;
        for (int offset = 0; offset < EepromSize; offset += 32)
            if (!current.Eeprom.Skip(offset).Take(32).SequenceEqual(saved.Eeprom.Skip(offset).Take(32)))
            {
                Program(false, saved.Eeprom, offset, 32);
                blocks++;
            }
        Record("EEPROM blocks acknowledged=" + blocks + " blockBytes=32. Verifying full EEPROM");
        Thread.Sleep(30); // The last EEPROM write may still be completing.
        Verify(false, saved.Eeprom, "EEPROM verification failed.");
    }

    public void Leave()
    {
        Send(2, 0x11, 1, 1);
        Record("Bootloader acknowledged the restart request");
    }

    public bool LeaveAfterVerification()
    {
        // A lost LEAVE reply can mean the verified sketch has already started.
        try { Leave(); return true; }
        catch (Exception ex)
        {
            Record("Restart unconfirmed after memory verification. " + ex.Message);
            Console.Error.WriteLine("Memory verified. Restart unconfirmed. Check the isolated board. " + ex.Message);
            return false;
        }
    }
}
