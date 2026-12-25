using System;
using System.IO;

// Model the stock Arduino AVR Boards 1.8.8 stk500boot.c at the frame boundary.
// Persistent arrays survive reset. There is no serial port or hardware fallback.
internal sealed class SimulatedMega : ILink
{
    public readonly byte[] Flash = new byte[262144], Eeprom = new byte[4096];
    public int FlashWrites, EepromWrites, Resets, Leaves;
    public Action BeforeFirstFlashWrite, AfterFirstFlashWrite;
    public Action DuringSecondRead;
    public bool CorruptChecksum, CorruptFlashWrite, CorruptEepromWrite, UnstableEeprom;
    public bool CorruptNextFlashRead, IgnoreReset, Disconnected, LoseLeaveReply;
    public byte HighFuse = 0xd8, LockBits = 0xcf;
    public readonly byte[] Signature = { 0x1e, 0x98, 0x01 };
    int address, eraseAddress;

    public SimulatedMega()
    {
        var seed = new Random(2560);
        seed.NextBytes(Flash);
        seed.NextBytes(Eeprom);
    }

    public void Reset()
    {
        Resets++;
        if (Disconnected) throw new IOException("Simulated USB disconnect");
        if (!IgnoreReset) address = eraseAddress = 0;
    }
    public void Dispose() { }

    static void Require(bool ok, string message)
    {
        if (!ok) throw new InvalidDataException("Simulated Mega: " + message);
    }

    static byte Checksum(byte[] bytes)
    {
        byte result = 0;
        foreach (byte b in bytes) result ^= b;
        return result;
    }

    public byte[] Exchange(byte[] frame)
    {
        if (Disconnected) throw new IOException("Simulated USB disconnect");
        Require(frame.Length >= 7 && frame[0] == 0x1b && frame[4] == 0x0e &&
            frame.Length == 6 + 256 * frame[2] + frame[3] && frame.Length <= 291 &&
            Checksum(frame) == 0, "invalid frame or checksum");
        byte[] command = new byte[frame.Length - 6];
        Array.Copy(frame, 5, command, 0, command.Length);
        byte[] data = Execute(command);
        byte[] response = new byte[data.Length + 6];
        response[0] = 0x1b;
        response[1] = frame[1];
        response[2] = (byte)(data.Length >> 8);
        response[3] = (byte)(data.Length & 255);
        response[4] = 0x0e;
        Array.Copy(data, 0, response, 5, data.Length);
        response[response.Length - 1] = Checksum(response);
        if (CorruptChecksum) response[response.Length - 1] ^= 1;
        return response;
    }

    byte[] Execute(byte[] cmd)
    {
        byte op = cmd[0];
        int size = cmd.Length < 3 ? 0 : 256 * cmd[1] + cmd[2];
        switch (op)
        {
            case 0x01: // SIGN_ON
                return new byte[] { op, 0, 8, 65, 86, 82, 73, 83, 80, 95, 50 };
            case 0x10: // ENTER_PROGMODE_ISP
                break;
            case 0x11: // LEAVE_PROGMODE_ISP
                Leaves++;
                if (LoseLeaveReply) throw new TimeoutException("Lost restart acknowledgement");
                break;
            case 0x1b:
                Require(cmd.Length >= 5 && cmd[4] < 3, "bad signature index");
                return new byte[] { op, 0, Signature[cmd[4]], 0 };
            case 0x1a:
                return new byte[] { op, 0, LockBits, 0 };
            case 0x18:
                Require(cmd.Length >= 4, "missing fuse selector");
                byte fuse = cmd[2] == 0x50 ? (byte)(cmd[3] == 8 ? 0xfd : 0xff) : HighFuse;
                return new byte[] { op, 0, fuse, 0 };
            case 0x06: // LOAD_ADDRESS converts words to bytes, even for EEPROM reads.
                Require(cmd.Length == 5 && (cmd[1] & 0x7f) == 0 && cmd[2] <= 1, "bad address");
                address = 2 * ((cmd[2] << 16) | (cmd[3] << 8) | cmd[4]);
                break;
            case 0x14:
            case 0x16:
                if (op == 0x16 && size == 64 && address == 0 && DuringSecondRead != null)
                    DuringSecondRead();
                byte[] memory = op == 0x14 ? Flash : Eeprom;
                Require(size > 0 && size <= 256 && address + size <= memory.Length &&
                    (op != 0x14 || ((address | size) & 1) == 0), "invalid read");
                byte[] result = new byte[size + 3];
                result[0] = op;
                Array.Copy(memory, address, result, 2, size);
                if (UnstableEeprom && op == 0x16 && size == 64) result[2] ^= 1;
                if (CorruptNextFlashRead && op == 0x14)
                {
                    result[2] ^= 1;
                    CorruptNextFlashRead = false;
                }
                address += size;
                return result;
            case 0x13:
                if (eraseAddress == 0 && BeforeFirstFlashWrite != null) BeforeFirstFlashWrite();
                Require(size == 256 && cmd.Length == 10 + size && address % 256 == 0 &&
                    address + size <= 0x3e000, "unaligned, partial or bootloader flash write");
                // The erase cursor is independent of LOAD_ADDRESS and stops before
                // the last 8 KiB of application memory. Programming only clears bits.
                if (eraseAddress < 0x3c000)
                {
                    for (int i = 0; i < 256; i++) Flash[eraseAddress++] = 0xff;
                }
                for (int i = 0; i < size; i++) Flash[address++] &= cmd[10 + i];
                if (CorruptFlashWrite) Flash[address - 1] ^= 1;
                FlashWrites++;
                // A timeout here loses the response after the page was programmed.
                if (FlashWrites == 1 && AfterFirstFlashWrite != null) AfterFirstFlashWrite();
                break;
            case 0x15:
                // Writes halve the loaded address and advance two per byte.
                Require(size > 0 && size <= 256 && cmd.Length == 10 + size &&
                    (address >> 1) + size <= Eeprom.Length, "bad EEPROM write");
                Array.Copy(cmd, 10, Eeprom, address >> 1, size);
                if (CorruptEepromWrite) Eeprom[address >> 1] ^= 1;
                address += 2 * size;
                EepromWrites++;
                break;
            default:
                throw new InvalidDataException("Unexpected Mega command 0x" + op.ToString("X2"));
        }
        return new byte[] { op, 0 };
    }
}
