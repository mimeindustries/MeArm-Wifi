// The USB connection to a MeArm that's running the MeArm-Serial firmware. Messages are JSON, one on each line.
//
// The connection is 'closed', then 'opening' until the arm has answered, and then 'open'. The page in the frame uses it
// through a LinkSocket (see app-link.js), which sets client.
(function(){
  var BAUD = 115200;  // the same as MEARM_SERIAL_BAUD in the firmware
  // An Uno takes about 2 seconds to start after connecting to it, and doesn't hear anything that's sent before then
  var ASK_EVERY = 500, GIVE_UP = 8000;
  // USB makers' numbers: Raspberry Pi, Arduino (two of them), and the chips on other makes of Uno
  var FILTERS = [0x2E8A, 0x2341, 0x2A03, 0x1A86, 0x0403, 0x10C4, 0x067B].map(function(id){ return {usbVendorId: id}; });

  class SerialLink extends EventTarget {
    constructor(serial){
      super();
      this.serial = serial;
      this.state = 'closed';
      this.error = '';
      this.client = null;       // gets every message from the arm: {message: function(text), closed: function()}
      this.paused = false;
      if(!serial) return;
      // Plugged back in
      serial.addEventListener('connect', (e) => {
        if(this.state === 'closed' && this.wanted) this.open(e.target);
      });
    }

    setState(state, error){
      this.state = state;
      this.error = error || '';
      this.dispatchEvent(new Event('statechange'));
    }

    // Has to be called from a click
    async choosePort(){
      if(this.state !== 'closed') return;
      let port;
      try {
        port = await this.serial.requestPort({filters: FILTERS});
      } catch(e) {
        return;   // nothing was chosen
      }
      await this.open(port);
    }

    // Use the port from last time, if there's only one that it could be
    async reconnect(){
      if(!this.serial) return;
      const ports = await this.serial.getPorts();
      if(ports.length === 1 && this.state === 'closed') await this.open(ports[0], true);
    }

    async open(port, quietly){
      if(this.state !== 'closed') return;
      this.setState('opening');
      this.port = port;
      try {
        await port.open({baudRate: BAUD});
        // A Pico doesn't send anything without this. Most computers turn it on by themselves
        await port.setSignals({dataTerminalReady: true, requestToSend: true}).catch(() => {});
      } catch(e) {
        console.log(e);
        await port.close().catch(() => {});
        this.port = null;
        return this.setState('closed', quietly ? '' : 'The USB port wouldn\'t open. Close anything else that\'s using it, like the Arduino IDE\'s Serial Monitor, and try again.');
      }
      this.wanted = true;
      this.paused = false;
      this.writer = port.writable.getWriter();
      this.finished = this.read(port);
      // Finish off anything that the last page left half sent, then ask who's there until it answers
      const ask = () => this.write('\n{"cmd":"version","id":"hello"}\n');
      this.asking = setInterval(ask, ASK_EVERY);
      this.givingUp = setTimeout(() => {
        this.close('MeArm isn\'t answering. Check that you chose the right port, and that the MeArm-Serial firmware is on the board.');
      }, GIVE_UP);
      ask();
    }

    async read(port){
      const decoder = new TextDecoder();
      let text = '';
      while(port.readable && this.port === port){
        this.reader = port.readable.getReader();
        try {
          while(true){
            const {value, done} = await this.reader.read();
            if(done) break;
            text += decoder.decode(value, {stream: true});
            const lines = text.split('\n');
            text = lines.pop().slice(-5000);
            lines.forEach((line) => this.receive(line.trim()));
          }
          break;   // close() was called
        } catch(e) {
          // It carries on after small mistakes, like noise on the cable. Otherwise it's been unplugged, and readable is null
          console.log(e);
        } finally {
          this.reader.releaseLock();
        }
      }
      if(this.port === port && !this.closing) this.close('MeArm was unplugged.');
    }

    receive(line){
      let msg;
      try {
        msg = JSON.parse(line);
      } catch(e) {
        if(line) console.log('Not a message from MeArm: ' + line);
        return;
      }
      if(!msg || typeof msg !== 'object') return;
      if(this.state === 'opening'){
        if(msg.id !== 'hello' || msg.status !== 'complete') return;
        clearInterval(this.asking);
        clearTimeout(this.givingUp);
        return this.setState('open');
      }
      // There's more than one answer if it was slow to start
      if(msg.id === 'hello') return;
      if(this.client) this.client.message(line);
    }

    // Send a message from the page in the frame
    send(text){
      if(this.state !== 'open') return;
      const cmd = JSON.parse(text).cmd;
      if(cmd === 'pause') this.paused = true;
      if(cmd === 'resume' || cmd === 'stop') this.paused = false;
      this.write(text + '\n');
    }

    write(text){
      // If this doesn't work then read() finds out as well
      this.writer.write(new TextEncoder().encode(text)).catch((e) => console.log(e));
    }

    // The page in the frame has gone. If it had paused the arm, then nothing else would start it again
    clientGone(client){
      if(this.client !== client) return;
      this.client = null;
      if(this.paused) this.send('{"cmd":"stop"}');
    }

    // Let go of the port, so that something else can use it
    disconnect(){
      this.wanted = false;
      return this.close();
    }

    async close(error){
      const port = this.port;
      if(!port || this.closing) return;
      this.closing = true;
      clearInterval(this.asking);
      clearTimeout(this.givingUp);
      // These fail if it's been unplugged
      await this.reader.cancel().catch(() => {});
      await this.finished;
      await this.writer.abort().catch(() => {});
      this.writer.releaseLock();
      await port.close().catch(() => {});
      this.port = null;
      this.closing = false;
      this.setState('closed', error);
      if(this.client) this.client.closed();
    }
  }

  window.SerialLink = SerialLink;
})();
