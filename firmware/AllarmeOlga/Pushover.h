/*
 * Pushover.h - libreria Pushover per ESP8266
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

#ifndef PUSHOVER_H
#define PUSHOVER_H

#include <Arduino.h>
#include <WiFiClientSecure.h>

enum SafeMode {
  SAFE = 0,
  UNSAFE = 1
};

class Pushover {
  private:
    String _token;
    String _user;
    bool _unsafe;
    String _message;
    String _device;
    String _title;
    String _url;
    String _url_title;
    int8_t _priority = 0;
    uint16_t _retry = 0;
    uint16_t _expire = 0;
    uint32_t _timestamp = 0;
    boolean _html = false;
    uint16_t _timeout = 5000;
    String _sound;

    static String urlEncode(const String& s);

  public:
    Pushover(String, String, bool = false);

    void setToken(String);
    void setUser(String);

    void setMessage(String);
    void setDevice(String);
    void setTitle(String);
    void setUrl(String);
    void setUrlTitle(String);
    void setPriority(int8_t);
    void setRetry(uint16_t);
    void setExpire(uint16_t);
    void setTimestamp(uint32_t);
    void setSound(String);
    void setHTML(boolean);
    void setTimeout(uint16_t);
    boolean send(void);
};

#endif
