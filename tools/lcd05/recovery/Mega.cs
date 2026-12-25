// Stock Arduino Mega 2560 USB bootloader only. See ArduinoCore-avr 1.8.8,
// bootloaders/stk500v2/stk500boot.c. No ISP, chip erase or configuration writes.
using System;
using System.IO;
using System.IO.Ports;
using System.Linq;
using System.Threading;

internal interface ILink : IDisposable
{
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
            // Same reset pulse as AVRDUDE's wiring programmer.
            Thread.Sleep(50);
            port.DtrEnable = port.RtsEnable = true;
            Thread.Sleep(1);
            port.DtrEnable = port.RtsEnable = false;
            Thread.Sleep(120);
            port.DiscardInBuffer();
        }
        catch { port.Dispose(); throw; }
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

    public void Dispose() { port.Dispose(); }
}

internal sealed class Mega
{
    readonly ILink link;
    byte sequence = 1;
    public const int FlashSize = 262144, EepromSize = 4096;
    public const int BootStart = 0x3e000, EraseEnd = 0x3c000;
    public readonly byte HighFuse, Locks;
    public bool WriteStarted { get; private set; }

    public Mega(ILink connection)
    {
        link = connection;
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
            if (indexed) Load(offset / 2);
            byte[] reply = Send(size + 3, (byte)(flash ? 0x14 : 0x16),
                (byte)(size >> 8), (byte)(size & 255), (byte)(flash ? 0x20 : 0xa0));
            Array.Copy(reply, 2, result, offset, size);
        }
        return result;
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
        WriteStarted = true;
        Send(2, request);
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
        WriteFlash(current.Flash, expected);
        if (!Read(false, false).SequenceEqual(current.Eeprom))
            throw new IOException("EEPROM differs from the pre-upload backup.");
    }

    void WriteFlash(byte[] current, byte[] expected)
    {
        // The stock erase cursor advances independently of LOAD_ADDRESS
        // and stops 8 KiB short of the boot section. Never write either area.
        if (!current.Skip(EraseEnd).SequenceEqual(expected.Skip(EraseEnd)))
            throw new IOException("Upper application or boot bytes differ. USB programming is unsafe.");
        int last = EraseEnd - 1;
        while (last >= 0 && current[last] == expected[last]) --last;
        for (int offset = 0; offset <= last; offset += 256)
            Program(true, expected, offset, 256);
        if (!Read(true, false).SequenceEqual(expected))
            throw new IOException("Flash verification failed. EEPROM was not written.");
    }

    public void Restore(Image current, Image saved)
    {
        current.RequireRestorable();
        saved.RequireRestorable();
        WriteFlash(current.Flash, saved.Flash);
        for (int offset = 0; offset < EepromSize; offset += 32)
            if (!current.Eeprom.Skip(offset).Take(32).SequenceEqual(saved.Eeprom.Skip(offset).Take(32)))
                Program(false, saved.Eeprom, offset, 32);
        Thread.Sleep(30); // The last EEPROM write may still be completing.
        if (!Read(false, false).SequenceEqual(saved.Eeprom))
            throw new IOException("EEPROM verification failed.");
    }

    public void Leave() { Send(2, 0x11, 1, 1); }
}
