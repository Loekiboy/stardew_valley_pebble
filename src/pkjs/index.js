// Het weer komt van de weerplugin die de gebruiker in de Pebble-app heeft gekozen. Is er geen
// plugin beschikbaar (oude app, geen toestemming, fout), dan halen we het zelf op bij Open-Meteo.
var weather = require('./weather');
var settings = require('./settings');

var PLUGIN_TIMEOUT_MS = 20000;
var SEND_ATTEMPTS = 3;
var SEND_RETRY_MS = 2000;

var subscription = null;
var pluginTimer = null;
var fallbackBusy = false;
var latestSend = {};

function send(key, value) {
  var number = latestSend[key] = (latestSend[key] || 0) + 1;
  var message = {};
  message[key] = value;
  function attempt(left) {
    if (number !== latestSend[key]) return;  // er is al een nieuwere waarde onderweg
    Pebble.sendAppMessage(message, function() {
      console.log(key + ' verzonden: ' + value);
    }, function() {
      console.log(key + ' verzenden mislukt');
      if (left > 1) setTimeout(function() { attempt(left - 1); }, SEND_RETRY_MS);
    });
  }
  attempt(SEND_ATTEMPTS);
}

function fetchOpenMeteo() {
  if (fallbackBusy) return;
  fallbackBusy = true;

  function fail(message) {
    fallbackBusy = false;
    console.log(message);
  }

  navigator.geolocation.getCurrentPosition(function(position) {
    var url = 'https://api.open-meteo.com/v1/forecast?latitude=' + position.coords.latitude +
              '&longitude=' + position.coords.longitude +
              '&current=weather_code,wind_speed_10m&wind_speed_unit=kmh';
    var xhr = new XMLHttpRequest();
    xhr.onload = function() {
      if (xhr.status < 200 || xhr.status >= 300) {
        fail('Weer API fout: HTTP ' + xhr.status);
        return;
      }
      var id = null;
      try {
        var current = JSON.parse(xhr.responseText).current;
        id = weather.fromWmo(current.weather_code, current.wind_speed_10m);
      } catch (e) { /* id blijft null */ }
      if (id === null) {
        fail('Kon weerdata niet lezen');
        return;
      }
      fallbackBusy = false;
      console.log('Weer van Open-Meteo');
      send('WEATHER_KEY', id);
    };
    xhr.onerror = function() { fail('Netwerkfout bij ophalen weer'); };
    xhr.ontimeout = xhr.onerror;
    try {
      xhr.open('GET', url);
      xhr.timeout = 15000;
      xhr.send();
    } catch (e) {
      fail('Weer ophalen geweigerd: ' + e);
    }
  }, function() {
    fail('Fout bij ophalen locatie');
  }, { timeout: 15000, maximumAge: 10 * 60 * 1000 });
}

function useFallback(reason) {
  clearTimeout(pluginTimer);
  console.log('Weerplugin niet bruikbaar (' + reason + '), val terug op Open-Meteo');
  fetchOpenMeteo();
}

// Opnieuw abonneren levert meteen een verse meting op; daarna houdt de plugin ons zelf bij.
function getWeather() {
  clearTimeout(pluginTimer);
  if (subscription) subscription.unsubscribe();
  subscription = null;

  if (typeof Pebble.subscribeToSource !== 'function') {
    useFallback('niet ondersteund');
    return;
  }

  pluginTimer = setTimeout(function() { useFallback('geen antwoord'); }, PLUGIN_TIMEOUT_MS);
  try {
    subscription = Pebble.subscribeToSource({
      category: 'weather',
      item: 'location',
      properties: ['condition', 'condition_code', 'wind_speed'],
      onData: function(envelope) {
        var id = weather.fromPlugin(envelope);
        if (id === null) {
          useFallback('geen weerdata');
          return;
        }
        clearTimeout(pluginTimer);
        console.log('Weer van Pebble-plugin');
        send('WEATHER_KEY', id);
      },
      onError: function(err) {
        useFallback(err.code);
      }
    });
  } catch (e) {
    useFallback(String(e));
  }
}

Pebble.addEventListener('ready', function() {
  // Ook hier: het horloge kan bij het opslaan van de instellingen buiten bereik zijn geweest
  send('HOLIDAY_COUNTRY', settings.getCountry());
  getWeather();
});
Pebble.addEventListener('appmessage', getWeather);  // het horloge vraagt om nieuw weer

// Berichten van de instellingenpagina
Pebble.addEventListener('configmessage', function(e) {
  var message = e.data || {};
  if (message.type === 'getSettings') {
    e.respond({ country: settings.getCountry(), countries: settings.countries });
  } else if (message.type === 'setCountry') {
    var ok = settings.setCountry(message.country);
    if (ok) send('HOLIDAY_COUNTRY', message.country);
    e.respond({ ok: ok });
  }
});
