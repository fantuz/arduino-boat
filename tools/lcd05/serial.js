// Optional RX3 source. Only connect() requests a device, from a user gesture.
// Pass bytes through unchanged, including partial sentences and CR/LF.
class ReceiverPort {
  static supported() {
    return typeof navigator !== "undefined" && typeof navigator.serial?.requestPort === "function";
  }

  constructor(onBytes, onEnd) {
    this.onBytes = onBytes;
    this.onEnd = onEnd;
    this.session = null;
  }

  async connect() {
    if (!ReceiverPort.supported()) throw new Error("Web Serial is unavailable in this browser.");
    if (this.session) throw new Error("A serial connection is already active.");
    const session = this.session = {};
    session.opening = this.open(session);
    await session.opening;
  }

  async open(session) {
    try {
      const port = await navigator.serial.requestPort();
      if (session.stopping) throw new Error("Connection cancelled.");
      await port.open({baudRate: 4800, dataBits: 8, stopBits: 1, parity: "none", flowControl: "none"});
      session.port = port;
      if (session.stopping) throw new Error("Connection cancelled.");
      if (!port.readable) throw new Error("The adapter has no readable stream.");
      session.reader = port.readable.getReader();
    } catch (error) {
      if (session.port) await session.port.close().catch(() => {});
      this.session = null;
      throw error;
    }
    session.reading = this.read(session);
  }

  async read(session) {
    let failure = null;
    try {
      while (!session.stopping) {
        const {value, done} = await session.reader.read();
        if (done || session.stopping) break;
        this.onBytes(value);
      }
    } catch (error) {
      failure = error;
    }
    session.reader.releaseLock();
    session.reader = null;
    try {
      await session.port.close();
    } catch (error) {
      failure = failure || error;
    }
    this.session = null;
    if (!session.stopping) this.onEnd(failure);
  }

  async disconnect() {
    const session = this.session;
    if (!session) return;
    if (!session.stopping) {
      session.stopping = true;
      // Wake a pending read. The read loop owns the lock and closes the port.
      if (session.reader) await session.reader.cancel().catch(() => {});
    }
    await session.opening.catch(() => {});
    await session.reading;
  }
}
