/*
 * Pushover.cpp - libreria Pushover per ESP8266
 *
 * Basata sulla libreria "Pushover" di ArduinoHannover (Pushover Library for ESP8266)
 * Origine: https://github.com/ArduinoHannover/Pushover
 * Copyright (C) gli autori originali (ArduinoHannover)
 * Licenza: GNU General Public License versione 2, come nel file LICENSE del
 * repository originale (nessuna clausola "versioni successive" indicata).
 * Il testo completo e' nel file LICENSE di questo repository.
 *
 * MODIFICATO da Giuseppe Mian (2025) per il progetto AllarmeOlga:
 *   - aggiunti setToken() e setUser()
 *   - send(): timeout reale, codifica URL, Content-Type, esito dal codice HTTP
 *   - header guard e inizializzazione dei membri
 */

#include "Pushover.h"

Pushover::Pushover(String token, String user, bool unsafe) {
  _token = token;
  _user = user;
  _unsafe = unsafe;
}
void Pushover::setToken(String token) { _token = token; }
void Pushover::setUser(String user) { _user = user; }
void Pushover::setMessage(String message) { _message = message; }
void Pushover::setDevice(String device) { _device = device; }
void Pushover::setTitle(String title) { _title = title; }
void Pushover::setUrl(String url) { _url = url; }
void Pushover::setUrlTitle(String url_title) { _url_title = url_title; }
void Pushover::setPriority(int8_t priority) { _priority = priority; }
void Pushover::setRetry(uint16_t retry) { _retry = retry; }
void Pushover::setExpire(uint16_t expire) { _expire = expire; }
void Pushover::setTimestamp(uint32_t timestamp) { _timestamp = timestamp; }
void Pushover::setSound(String sound) { _sound = sound; }
void Pushover::setTimeout(uint16_t timeout) { _timeout = timeout; }
void Pushover::setHTML(boolean html) { _html = html; }

// Codifica "percent-encoding" (application/x-www-form-urlencoded), byte per byte (UTF-8 incluso)
String Pushover::urlEncode(const String& s) {
  String out;
  out.reserve(s.length() * 3);
  const char* hex = "0123456789ABCDEF";
  for (unsigned int i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
        c == '-' || c == '_' || c == '.' || c == '~') {
      out += (char)c;
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 0x0F];
    }
  }
  return out;
}

boolean Pushover::send(void) {
  WiFiClientSecure client;
  if (_unsafe) {
    client.setInsecure();
  }
  client.setTimeout(_timeout);

  if (!client.connect("api.pushover.net", 443)) {
    return false;
  }

  String post = String("token=") + urlEncode(_token) + "&user=" + urlEncode(_user) +
                "&title=" + urlEncode(_title) + "&message=" + urlEncode(_message) +
                "&priority=" + _priority + "&retry=" + _retry + "&expire=" + _expire;
  if (_device.length() > 0)    post += "&device=" + urlEncode(_device);
  if (_url.length() > 0)       post += "&url=" + urlEncode(_url);
  if (_url_title.length() > 0) post += "&url_title=" + urlEncode(_url_title);
  if (_sound.length() > 0)     post += "&sound=" + urlEncode(_sound);
  if (_timestamp != 0)         post += String("&timestamp=") + _timestamp;
  if (_html == true)           post += "&html=1";

  String http = String("POST /1/messages.json HTTP/1.1\r\n") +
                "Host: api.pushover.net\r\n" +
                "Connection: close\r\n" +
                "Content-Type: application/x-www-form-urlencoded\r\n" +
                "Content-Length: " + post.length() + "\r\n\r\n" + post;
  client.print(http);

  // Attende la risposta fino al timeout configurato
  unsigned long start = millis();
  while (!client.available() && client.connected() && (millis() - start) < _timeout) {
    delay(10);
  }
  if (!client.available()) {
    client.stop();
    return false;
  }

  // Prima riga della risposta, es. "HTTP/1.1 200 OK"
  String statusLine = client.readStringUntil('\n');
  client.stop();
  return statusLine.indexOf(" 200") != -1;
}
