// Instellingen: het land waarvan de feestdagen worden getoond. De pagina zelf is src/config.html.
var countries = require('./countries');

var COUNTRY_KEY = 'holidayCountry';
var DEFAULT_COUNTRY = 'US';

function isKnown(code) {
  return countries.some(function(country) { return country[0] === code; });
}

function getCountry() {
  var code = localStorage.getItem(COUNTRY_KEY);
  return isKnown(code) ? code : DEFAULT_COUNTRY;
}

function setCountry(code) {
  if (!isKnown(code)) return false;
  localStorage.setItem(COUNTRY_KEY, code);
  return true;
}

module.exports = { countries: countries, getCountry: getCountry, setCountry: setCountry };
