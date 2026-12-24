// Vertaalt weerdata naar de icoon-id's van het horloge.
var SUN = 0, RAIN = 1, SNOW = 2, THUNDER = 3, WIND = 4;

var STRONG_WIND_KMH = 40;

var KMH_PER_UNIT = { 'km/h': 1, 'm/s': 3.6, 'mph': 1.609344, 'knots': 1.852 };

// Er is geen apart icoon voor bewolkt of mist: die vallen, net als helder, onder zon.
var PLUGIN_CODES = {
  sun: SUN,
  partly_cloudy: SUN,
  cloudy: SUN,
  light_rain: RAIN,
  heavy_rain: RAIN,
  light_snow: SNOW,
  heavy_snow: SNOW,
  rain_and_snow: SNOW
};

// WMO weather codes van Open-Meteo
function fromWmo(code, windKmh) {
  if (typeof code !== 'number') return null;
  if (code >= 95) return THUNDER;
  if ((code >= 71 && code <= 77) || code === 85 || code === 86) return SNOW;
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return RAIN;
  return windKmh >= STRONG_WIND_KMH ? WIND : SUN;
}

function textOf(property) {
  if (!property) return '';
  return (property.longText && property.longText.text) ||
         (property.shortText && property.shortText.text) || '';
}

// Update van een Pebble-weerplugin (weather/location). De eerste plaats is de voorkeursplaats
// van de gebruiker. Geeft null als de plugin (nog) geen bruikbaar weer heeft.
function fromPlugin(envelope) {
  var location = envelope && envelope.instances && envelope.instances[0];
  if (!location || !location.properties) return null;
  var properties = location.properties;

  // De plugincodes kennen geen onweer; sommige plugins noemen het alleen in de omschrijving.
  // Alleen shortText: longText kan een voorspelling voor later op de dag zijn.
  var condition = properties.condition && properties.condition.shortText;
  if (condition && /thunder|onweer/i.test(condition.text)) return THUNDER;

  var code = textOf(properties.condition_code);
  if (!PLUGIN_CODES.hasOwnProperty(code)) return null;

  var wind = properties.wind_speed && properties.wind_speed.numericValue;
  var windKmh = wind ? wind.value * (KMH_PER_UNIT[wind.unit] || 1) : 0;
  if (PLUGIN_CODES[code] === SUN && windKmh >= STRONG_WIND_KMH) return WIND;
  return PLUGIN_CODES[code];
}

module.exports = { fromWmo: fromWmo, fromPlugin: fromPlugin };
