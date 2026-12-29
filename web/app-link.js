// Connects MeArm's page to the USB connection in the page around it, in place of the WebSocket that it uses over WiFi.
// tools/build-usb-page.js adds this to app.html.
(function(){
  // This page needs the one around it
  if(window.parent === window){
    window.location.replace('./' + window.location.search);
    return;
  }
  var link = window.parent.mearmLink;
  var current;

  // Works like the parts of WebSocket that mime-app-libs uses
  var LinkSocket = function(){
    var self = this;
    this.readyState = LinkSocket.CONNECTING;
    current = link.client = this;
    setTimeout(function(){
      if(self.readyState !== LinkSocket.CONNECTING) return;
      if(link.state !== 'open') return self.closed();
      self.readyState = LinkSocket.OPEN;
      if(self.onopen) self.onopen();
    }, 0);
  };
  LinkSocket.CONNECTING = 0;
  LinkSocket.OPEN = 1;
  LinkSocket.CLOSED = 3;
  LinkSocket.prototype = {
    send: function(text){ link.send(text); },
    close: function(){
      var self = this;
      setTimeout(function(){ self.closed(); }, 0);
    },
    // The link calls these
    message: function(text){
      if(this.readyState === LinkSocket.OPEN && this.onmessage) this.onmessage({data: text});
    },
    closed: function(){
      if(this.readyState === LinkSocket.CLOSED) return;
      this.readyState = LinkSocket.CLOSED;
      if(this.onclose) this.onclose(new CloseEvent('close'));
    }
  };

  // The page calls this instead of connecting to an address
  window.connectOverUSB = function(mearm){
    window.WebSocket = LinkSocket;
    var connect = function(){
      if(link.state === 'open') mearm.connect('usb');
    };
    link.addEventListener('statechange', connect);
    window.addEventListener('pagehide', function(){
      link.removeEventListener('statechange', connect);
      link.clientGone(current);
    });
    connect();

    // Let go of the USB port, e.g. to upload a new sketch
    document.addEventListener('click', function(e){
      if(e.target.closest && e.target.closest('.usbDisconnect')) link.disconnect();
    });
  };
})();
