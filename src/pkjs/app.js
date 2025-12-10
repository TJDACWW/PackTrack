// PackTrack - PebbleKit JS
// This file handles communication between phone and watch

var configUrl = 'https://tjdacww.github.io/PackTrack/packtrack-config.html';

// Listen for when the watchface is opened
Pebble.addEventListener('ready', function(e) {
  console.log('PebbleKit JS ready!');
});

// Listen for when configuration is shown
Pebble.addEventListener('showConfiguration', function(e) {
  // Get current configuration
  var config = localStorage.getItem('config');
  var url = configUrl;
  
  if (config) {
    url += '?config=' + encodeURIComponent(config);
  }
  
  console.log('Showing configuration at: ' + url);
  Pebble.openURL(url);
});

// Listen for when configuration window returns
Pebble.addEventListener('webviewclosed', function(e) {
  if (e && e.response) {
    console.log('Configuration closed with data');
    
    try {
      var config = JSON.parse(decodeURIComponent(e.response));
      console.log('Parsed config:', JSON.stringify(config));
      
      // Save configuration locally
      localStorage.setItem('config', JSON.stringify(config));
      
      // Send clear signal first
      sendMessage({
        'KEY_CLEAR_ALL': 1
      });
      
      // Wait a bit, then send shipments
      setTimeout(function() {
        sendShipmentsToWatch(config.shipments);
      }, 500);
      
    } catch (err) {
      console.log('Error parsing configuration: ' + err);
    }
  } else {
    console.log('Configuration closed without data');
  }
});

// Send shipments to watch
function sendShipmentsToWatch(shipments) {
  if (!shipments || shipments.length === 0) {
    console.log('No shipments to send');
    return;
  }
  
  console.log('Sending ' + shipments.length + ' shipments to watch');
  
  // Send each shipment with a delay to avoid overwhelming the watch
  shipments.forEach(function(shipment, index) {
    setTimeout(function() {
      sendShipment(shipment, index);
    }, index * 500);
  });
}

// Send individual shipment
function sendShipment(shipment, index) {
  var message = {
    'KEY_INDEX': index,
    'KEY_SHIPMENT_NAME': shipment.name || 'Untitled',
    'KEY_TRACKING_CODE': shipment.trackingCode || 'NO-CODE',
    'KEY_STATUS': shipment.status || 'Unknown status'
  };
  
  console.log('Sending shipment ' + index + ': ' + shipment.name);
  sendMessage(message);
}

// Helper function to send messages
function sendMessage(message) {
  Pebble.sendAppMessage(message,
    function(e) {
      console.log('Message sent successfully');
    },
    function(e) {
      console.log('Message failed: ' + JSON.stringify(e));
    }
  );
}

// Listen for messages from watch
Pebble.addEventListener('appmessage', function(e) {
  console.log('Received message from watch: ' + JSON.stringify(e.payload));
});