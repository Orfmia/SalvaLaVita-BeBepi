/*
 * AllarmeOlga - firmware per ESP8266
 * Copyright (C) 2025 Giuseppe Mian
 *
 * Questo programma e' software libero: puoi ridistribuirlo e/o modificarlo secondo i
 * termini della GNU General Public License versione 2 (vedi file LICENSE).
 * Incorpora la libreria Pushover (Pushover.cpp/.h), distribuita con licenza GPL 2.0.
 */

/* 
 * Allarme Olga - Versione A015
 * settare scheda: NodeMCU 1.0 (ESP12E Module)
 *
 * Novita' rispetto alla A014:
 *  - modalita' SAFE: il contatore RTC viene azzerato prima del riavvio (niente loop infinito)
 *  - watchdog MQTT: disattivato se il server MQTT non e' configurato, timeout portato a 3 ore
 *  - Pushover: invio non bloccante con ritentativi ogni 10 s per 10 minuti (come "expire")
 *  - MQTT: un allarme scattato con broker offline viene pubblicato alla riconnessione
 *  - libreria Pushover: timeout reale, codifica URL, Content-Type
 * Debug disattivato (vedi DEBUG_ENABLE).
 */

#include <FS.h>                   
#include <LittleFS.h>             
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiManager.h>          
#include <ArduinoJson.h>          
#include <PubSubClient.h>
#include <ArduinoOTA.h>
#include "Pushover.h"
#include <time.h>                 

// struttura RTC sopra tutto

#define RTC_MAGIC 0xA55A1234

struct {
  uint32_t magic;
  uint32_t rebootCounter;
} rtcData;


// ================= GESTIONE DEBUG =================
//#define DEBUG_ENABLE  

#ifdef DEBUG_ENABLE
  #define debugSetup() Serial.begin(115200)
  void debugLog(const __FlashStringHelper* tag, const __FlashStringHelper* msg) { 
    Serial.printf("[%S] %S\n", tag, msg); 
  }
  void debugLog(const char* tag, const char* msg) { 
    Serial.printf("[%s] %s\n", tag, msg); 
  }
  void debugLogF(const char* tag, const char* format, ...) {
    char buffer[128];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    Serial.printf("[%s] %s\n", tag, buffer);
  }
#else
  #define debugSetup()
  #define debugLog(tag, message)
  #define debugLogF(tag, format, ...)
#endif

// ================= HARDWARE & COSTANTI =================
#define PIN_ALARM 4   
#define LedLamp   2   
#define WATCHDOG_TIMEOUT 10800000UL // 3 ore senza MQTT (solo se il server e' configurato)
#define NTP_SYNC_TIMEOUT 20         // Tentativi sincronizzazione NTP
#define MQTT_RETRY_INTERVAL 5000    // Intervallo retry MQTT (ms)
#define HEAP_CHECK_INTERVAL 30000   // Controllo heap ogni 30s
#define PUSH_RETRY_INTERVAL 10000UL // Ritentativo Pushover ogni 10 s
#define PUSH_EXPIRE_MS      600000UL // Si smette di ritentare dopo 10 minuti

// === COSTANTI ORARIO ===
#define NTP_SERVER1 "pool.ntp.org"
#define NTP_SERVER2 "time.google.com"
#define TZ_INFO "CET-1CEST,M3.5.0,M10.5.0/3"

// ================= PARAMETRI CONFIGURAZIONE =================
// I valori sensibili (password MQTT, chiavi Pushover, nomi dispositivi) NON sono
// nel codice: si trovano in "segreti.h" (copia di "segreti.h.example", escluso da Git).
// Sono solo valori di partenza: dal portale di configurazione (AP "AllarmeOlga_AP")
// si possono cambiare senza ricompilare; vengono poi salvati in /config.json.
#include "segreti.h"

char mqtt_server[41] = DEFAULT_MQTT_SERVER;
char mqtt_port[6]    = "1883";
char mqtt_user[21]   = DEFAULT_MQTT_USER;
char mqtt_pass[21]   = DEFAULT_MQTT_PASS;
char mqtt_topic[51]  = DEFAULT_MQTT_TOPIC;

char static_ip[16]   = "192.168.1.158";
char static_gw[16]   = "192.168.1.1";
char static_sn[16]   = "255.255.255.0";
char static_dns[16]  = "192.168.1.1";

char push_token[31]   = DEFAULT_PUSH_TOKEN;
char push_user[31]    = DEFAULT_PUSH_USER;
char push_devices[51] = DEFAULT_PUSH_DEVICES;   // nomi dispositivi Pushover separati da virgola



bool shouldSaveConfig = false;
bool pushoverEnabled = false;  // Flag per sapere se Pushover è configurato


unsigned long lastWiFiOk = 0;
#define WIFI_TIMEOUT 1800000UL  // 30 minuti 


// ================= OGGETTI =================
WiFiClient espClient;
PubSubClient client(espClient);
Pushover staticPushover("", "", UNSAFE);
Pushover* pushover = &staticPushover;


// ================= VARIABILI STATO =================
int lastState = HIGH;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;
unsigned long lastMqttAttempt = 0;
unsigned long lastHeapCheck = 0;
unsigned long lastSuccessMqtt = 0; 

// Allarme MQTT scattato quando il broker era irraggiungibile (da pubblicare alla riconnessione)
bool mqttMissedAlarm = false;

// Invio Pushover non bloccante con ritentativi
bool pushPending = false;
char pushTimestamp[50] = "";
unsigned long pushStart = 0;
unsigned long pushNextTry = 0;

// ================= UTILITIES =================
void ledOn()  { digitalWrite(LedLamp, LOW); }
void ledOff() { digitalWrite(LedLamp, HIGH); }
void saveConfigCallback() { shouldSaveConfig = true; }

/**
 * Copia sicura di stringhe con controllo bounds
 */
void safeStrCopy(char* dest, const char* src, size_t size) {
  if (!dest || size == 0) return;
  if (!src) {
    dest[0] = '\0';
    return;
  }
  strncpy(dest, src, size - 1);
  dest[size - 1] = '\0';
}

/**
 * Ottiene timestamp formattato con validazione
 */
void getTimestamp(char* buffer, size_t len) {
  if (!buffer || len == 0) return;
  
  time_t now = time(nullptr);
  struct tm* p_tm = localtime(&now);
  
  // Verifica se l'orario è sincronizzato (anno >= 2020)
  if (p_tm == nullptr || p_tm->tm_year + 1900 < 2020) {
    safeStrCopy(buffer, "Orario non disponibile", len);
  } else {
    strftime(buffer, len, "%d/%m/%Y alle %H:%M:%S", p_tm);
  }
}

/**
 * Attende la sincronizzazione NTP
 */
bool waitForNTPSync() {
  debugLog(F("NTP"), F("Sincronizzazione in corso..."));
  
  time_t now = time(nullptr);
  int retry = 0;
  
  while (now < 100000 && retry < NTP_SYNC_TIMEOUT) {
    delay(500);
    now = time(nullptr);
    retry++;
    
    if (retry % 4 == 0) {  // Ogni 2 secondi
      debugLogF("NTP", "Tentativo %d/%d", retry / 4, NTP_SYNC_TIMEOUT / 4);
    }
  }
  
  if (now >= 100000) {
    struct tm* p_tm = localtime(&now);
    debugLogF("NTP", "Sincronizzato: %02d/%02d/%d %02d:%02d:%02d", 
              p_tm->tm_mday, p_tm->tm_mon + 1, p_tm->tm_year + 1900,
              p_tm->tm_hour, p_tm->tm_min, p_tm->tm_sec);
    return true;
  } else {
    debugLog(F("NTP"), F("ATTENZIONE: Sincronizzazione fallita!"));
    return false;
  }
}

// ================= GESTIONE FILE SYSTEM =================
/**
 * Carica configurazione da file JSON
 */
void setupFileSystem() {
  if (!LittleFS.begin()) {
    debugLog(F("FS"), F("Errore mount LittleFS"));
    return;
  }
  
  debugLog(F("FS"), F("LittleFS montato correttamente"));
  
  if (!LittleFS.exists("/config.json")) {
    debugLog(F("FS"), F("File config.json non trovato"));
    return;
  }
  
  File configFile = LittleFS.open("/config.json", "r");
  if (!configFile) {
    debugLog(F("FS"), F("Errore apertura config.json"));
    return;
  }
  
  size_t size = configFile.size();
  debugLogF("FS", "Dimensione config: %d bytes", size);
  
  JsonDocument doc; 
  DeserializationError error = deserializeJson(doc, configFile);
  configFile.close();
  
  if (error) {
    debugLogF("FS", "Errore parsing JSON: %s", error.c_str());
    return;
  }
  
  // Carica parametri con validazione
  safeStrCopy(mqtt_server, doc["mqtt_server"] | "", sizeof(mqtt_server));
  safeStrCopy(mqtt_port,   doc["mqtt_port"] | "1883", sizeof(mqtt_port));
  safeStrCopy(mqtt_user,   doc["mqtt_user"] | "", sizeof(mqtt_user));
  safeStrCopy(mqtt_pass,   doc["mqtt_pass"] | "", sizeof(mqtt_pass));
  safeStrCopy(mqtt_topic,  doc["mqtt_topic"] | "AllarmeOlga/stato", sizeof(mqtt_topic));
  
  safeStrCopy(static_ip,   doc["static_ip"] | "", sizeof(static_ip));
  safeStrCopy(static_gw,   doc["static_gw"] | "", sizeof(static_gw));
  safeStrCopy(static_sn,   doc["static_sn"] | "", sizeof(static_sn));
  safeStrCopy(static_dns,  doc["static_dns"] | "", sizeof(static_dns));
  
  safeStrCopy(push_token,  doc["push_token"] | "", sizeof(push_token));
  safeStrCopy(push_user,   doc["push_user"] | "", sizeof(push_user));
  safeStrCopy(push_devices, doc["push_dev"] | "", sizeof(push_devices)); 
  
  debugLog(F("FS"), F("Configurazione caricata"));
}

/**
 * Salva configurazione su file JSON
 */
void saveConfigFile() {
  JsonDocument doc;
  
  doc["mqtt_server"] = mqtt_server;
  doc["mqtt_port"]   = mqtt_port;
  doc["mqtt_user"]   = mqtt_user;
  doc["mqtt_pass"]   = mqtt_pass;
  doc["mqtt_topic"]  = mqtt_topic;
  doc["static_ip"]   = static_ip;
  doc["static_gw"]   = static_gw;
  doc["static_sn"]   = static_sn;
  doc["static_dns"]  = static_dns;
  doc["push_token"]  = push_token;
  doc["push_user"]   = push_user;
  doc["push_dev"]    = push_devices;

  File configFile = LittleFS.open("/config.json", "w");
  if (!configFile) {
    debugLog(F("FS"), F("Errore salvataggio config"));
    return;
  }
  
  serializeJson(doc, configFile);
  configFile.close();
  debugLog(F("FS"), F("Configurazione salvata"));
}

// ================= MQTT =================
/**
 * Mantiene connessione MQTT con watchdog
 */
void maintainMqtt() {
  // Se connesso, esegui loop e aggiorna watchdog
  if (client.connected()) {
    client.loop();
    lastSuccessMqtt = millis();
    return;
  }

  // Senza server configurato il watchdog MQTT non ha senso
  if (strlen(mqtt_server) == 0) {
    lastSuccessMqtt = millis();
    return;
  }

  // Watchdog: se disconnesso troppo a lungo, riavvia
  if (millis() - lastSuccessMqtt > WATCHDOG_TIMEOUT) {
    debugLog(F("MQTT"), F("Watchdog scattato - riavvio!"));
    delay(1000);
    ESP.restart();
  }

  // Retry connection con intervallo
  unsigned long now = millis();
  if (now - lastMqttAttempt > MQTT_RETRY_INTERVAL) {
    lastMqttAttempt = now;
    
    // Verifica che i parametri siano configurati
    if (strlen(mqtt_server) == 0) {
      debugLog(F("MQTT"), F("Server non configurato"));
      return;
    }
    
    char clientId[30];
    snprintf(clientId, sizeof(clientId), "AllarmeOlga-%08X", ESP.getChipId());
    
    debugLogF("MQTT", "Connessione a %s:%s...", mqtt_server, mqtt_port);
    
    bool connected;
    if (strlen(mqtt_user) > 0) {
      // Connessione con autenticazione
      connected = client.connect(clientId, mqtt_user, mqtt_pass, 
                                 mqtt_topic, 1, true, "offline");
    } else {
      // Connessione senza autenticazione
      connected = client.connect(clientId, mqtt_topic, 1, true, "offline");
    }
    
    if (connected) {
      debugLog(F("MQTT"), F("Connesso!"));
      
      // Pubblica stato iniziale
      // Se un allarme e' scattato mentre il broker era offline, lo pubblica comunque
      if (mqttMissedAlarm) {
        client.publish(mqtt_topic, "1", true);
        mqttMissedAlarm = false;
      }
      const char* initialState = (digitalRead(PIN_ALARM) == LOW) ? "1" : "0";
      client.publish(mqtt_topic, initialState, true);
      
      lastSuccessMqtt = millis();
    } else {
      debugLogF("MQTT", "Errore connessione: %d", client.state());
    }
  }
}

// ================= PUSHOVER =================
/**
 * Inizializza Pushover solo se configurato
 */

void setupPushover() {

  if (strlen(push_token) == 0 || strlen(push_user) == 0) {
    debugLog(F("PUSH"), F("Non configurato (disabilitato)"));
    pushoverEnabled = false;
    return;
  }

  staticPushover.setToken(push_token);
  staticPushover.setUser(push_user);

  pushoverEnabled = true;
  debugLog(F("PUSH"), F("Inizializzato correttamente"));
}



 
/**
 * Invia notifica Pushover di allarme
 */
bool sendPushoverAlert(const char* timestamp) {
  if (!pushoverEnabled || pushover == nullptr) {
    return true;   // niente da inviare: non ritentare
  }
  
  // Buffer più grande per sicurezza (120 caratteri)
  char msg[120];
  snprintf(msg, sizeof(msg), "🚨 Allarme richiesto il:\n%s", timestamp);
  
  // Configurazione notifica priorità emergenza
  pushover->setTitle("⚠️ ALLARME OLGA");
  pushover->setMessage(msg);
  
  // Imposta devices solo se configurati
  if (strlen(push_devices) > 0) {
    pushover->setDevice(push_devices);
  }
  
  pushover->setPriority(2);      // Emergenza (richiede conferma)
  pushover->setRetry(120);       // Retry ogni 2 minuti
  pushover->setExpire(600);      // Scade dopo 10 minuti
  pushover->setSound("AllarmeOlga");   // Suono sirena
  
  // Invio con gestione errori
  if (pushover->send()) {
    debugLog(F("PUSH"), F("✓ Notifica inviata"));
    return true;
  }
  debugLog(F("PUSH"), F("✗ Errore invio notifica"));
  return false;
}

/**
 * Mette in coda l'invio Pushover (il primo tentativo parte subito dal loop)
 */
void queuePushoverAlert(const char* timestamp) {
  if (!pushoverEnabled) return;
  safeStrCopy(pushTimestamp, timestamp, sizeof(pushTimestamp));
  pushStart = millis();
  pushNextTry = millis();
  pushPending = true;
}

/**
 * Gestisce tentativi e ritentativi dell'invio Pushover
 */
void handlePushover() {
  if (!pushPending) return;
  unsigned long now = millis();
  if ((long)(now - pushNextTry) < 0) return;

  if (now - pushStart > PUSH_EXPIRE_MS) {
    debugLog(F("PUSH"), F("Ritentativi esauriti"));
    pushPending = false;
    return;
  }

  if (WiFi.status() == WL_CONNECTED && sendPushoverAlert(pushTimestamp)) {
    pushPending = false;
  } else {
    pushNextTry = millis() + PUSH_RETRY_INTERVAL;
  }
}

// ================= SETUP =================
void setup() {
  debugSetup();
  
  
  // Legge contenuto RTC
  ESP.rtcUserMemoryRead(0, (uint32_t*)&rtcData, sizeof(rtcData));
  
  // Se magic non valida → inizializza struttura
  if (rtcData.magic != RTC_MAGIC) {
    rtcData.magic = RTC_MAGIC;
    rtcData.rebootCounter = 0;
  }
  
  // Incrementa contatore reboot
  rtcData.rebootCounter++;
  
  // Scrive nuovamente in RTC
  ESP.rtcUserMemoryWrite(0, (uint32_t*)&rtcData, sizeof(rtcData));
  
  debugLogF("SYS", "Reboot counter: %u", rtcData.rebootCounter);


  
  if (rtcData.rebootCounter > 5) {
    debugLog(F("SYS"), F("TROPPI REBOOT - Modalita SAFE"));

    // Azzera il contatore PRIMA del riavvio, altrimenti la memoria RTC
    // (che sopravvive al riavvio software) rimetterebbe subito in modalita' SAFE
    rtcData.rebootCounter = 0;
    ESP.rtcUserMemoryWrite(0, (uint32_t*)&rtcData, sizeof(rtcData));

    WiFiManager wm;
    wm.resetSettings();   // Cancella credenziali WiFi

    delay(2000);
    ESP.restart();
  }

  delay(100);  // Stabilizzazione seriale



  
  
  debugLog(F("SYS"), F("================================="));
  debugLog(F("SYS"), F("  ALLARME OLGA - v.A015"));
  debugLog(F("SYS"), F("================================="));
  
  // Seed random da chip ID
  randomSeed(ESP.getChipId());
  
  // Configurazione GPIO
  pinMode(PIN_ALARM, INPUT_PULLUP);
  pinMode(LedLamp, OUTPUT);
  ledOn();  // LED acceso durante setup
  
  // Carica configurazione
  setupFileSystem();
  
  // Configurazione IP statico se presente
  IPAddress ip, gw, sn, dns;
  if (strlen(static_ip) > 0 && ip.fromString(static_ip)) {
    // Validazione completa di tutti i parametri
    bool validConfig = true;
    validConfig &= gw.fromString(static_gw);
    validConfig &= sn.fromString(static_sn);
    validConfig &= dns.fromString(static_dns);
    
    if (validConfig) {
      WiFi.config(ip, gw, sn, dns);
      debugLogF("NET", "IP Statico: %s", static_ip);
    } else {
      debugLog(F("NET"), F("Config IP statico invalida, uso DHCP"));
    }
  } else {
    debugLog(F("NET"), F("Uso DHCP"));
  }

  // WiFiManager con parametri personalizzati
  WiFiManager wm;
  wm.setSaveConfigCallback(saveConfigCallback);
  wm.setConfigPortalTimeout(180);  // 3 minuti timeout portale

  // Parametri configurazione
  WiFiManagerParameter custom_mqtt_server("server", "MQTT Server", mqtt_server, 40);
  WiFiManagerParameter custom_mqtt_port("port", "Porta MQTT", mqtt_port, 6);
  WiFiManagerParameter custom_mqtt_user("user", "MQTT User", mqtt_user, 20);
  WiFiManagerParameter custom_mqtt_pass("pass", "MQTT Password", mqtt_pass, 20);
  WiFiManagerParameter custom_mqtt_topic("topic", "Topic Stato", mqtt_topic, 50);
  WiFiManagerParameter custom_p_tok("ptok", "Pushover Token", push_token, 30);
  WiFiManagerParameter custom_p_user("pusr", "Pushover User", push_user, 30);
  WiFiManagerParameter custom_p_dev("pdev", "Pushover Devices (sep ,)", push_devices, 50);

  wm.addParameter(&custom_mqtt_server);
  wm.addParameter(&custom_mqtt_port);
  wm.addParameter(&custom_mqtt_user);
  wm.addParameter(&custom_mqtt_pass);
  wm.addParameter(&custom_mqtt_topic);
  wm.addParameter(&custom_p_tok);
  wm.addParameter(&custom_p_user);
  wm.addParameter(&custom_p_dev);

  // Connessione WiFi
  debugLog(F("WiFi"), F("Connessione in corso..."));
  //if (!wm.autoConnect("AllarmeOlga_AP", "olga2025")) {
  if (!wm.autoConnect("AllarmeOlga_AP")) {
    debugLog(F("WiFi"), F("Timeout - riavvio"));
    delay(3000);
    ESP.restart();
  }

  debugLogF("WiFi", "Connesso! IP: %s", WiFi.localIP().toString().c_str());
  debugLogF("WiFi", "RSSI: %d dBm", WiFi.RSSI());

  // Salvataggio configurazione se modificata
  if (shouldSaveConfig) {
    debugLog(F("CFG"), F("Salvataggio nuovi parametri..."));
    
    safeStrCopy(mqtt_server, custom_mqtt_server.getValue(), sizeof(mqtt_server));
    safeStrCopy(mqtt_port,   custom_mqtt_port.getValue(),   sizeof(mqtt_port));
    safeStrCopy(mqtt_user,   custom_mqtt_user.getValue(),   sizeof(mqtt_user));
    safeStrCopy(mqtt_pass,   custom_mqtt_pass.getValue(),   sizeof(mqtt_pass));
    safeStrCopy(mqtt_topic,  custom_mqtt_topic.getValue(),  sizeof(mqtt_topic));
    safeStrCopy(push_token,  custom_p_tok.getValue(),       sizeof(push_token));
    safeStrCopy(push_user,   custom_p_user.getValue(),      sizeof(push_user));
    safeStrCopy(push_devices,custom_p_dev.getValue(),       sizeof(push_devices));
    
    saveConfigFile();
    
    debugLog(F("CFG"), F("Riavvio per applicare..."));
    delay(2000);
    ESP.restart();
  }

  // Sincronizzazione orario
  configTime(0, 0, NTP_SERVER1, NTP_SERVER2);
  setenv("TZ", TZ_INFO, 1);
  tzset();
  waitForNTPSync();  // Attende sincronizzazione
  
  // Setup OTA
  ArduinoOTA.setHostname("AllarmeOlga");
  ArduinoOTA.onStart([]() {
    debugLog(F("OTA"), F("Aggiornamento iniziato"));
    ledOn();
  });
  ArduinoOTA.onEnd([]() {
    debugLog(F("OTA"), F("Aggiornamento completato"));
  });
  ArduinoOTA.onError([](ota_error_t error) {
    debugLogF("OTA", "Errore[%u]", error);
  });
  ArduinoOTA.begin();
  debugLog(F("OTA"), F("Abilitato"));
  
  // Setup MQTT
  if (strlen(mqtt_server) > 0) {
    client.setServer(mqtt_server, atoi(mqtt_port));
    client.setKeepAlive(60);
    client.setSocketTimeout(15);
    debugLogF("MQTT", "Configurato: %s:%s", mqtt_server, mqtt_port);
  } else {
    debugLog(F("MQTT"), F("ATTENZIONE: Server non configurato!"));
  }
  
  // Setup Pushover
  setupPushover();
  
  // Inizializza watchdog
  lastSuccessMqtt = millis();
  
  // Setup completato
  debugLogF("SYS", "Free Heap: %d bytes", ESP.getFreeHeap());
  debugLog(F("SYS"), F("================================="));
  debugLog(F("SYS"), F("  SISTEMA PRONTO"));
  debugLog(F("SYS"), F("================================="));
  rtcData.rebootCounter = 0;
  ESP.rtcUserMemoryWrite(0, (uint32_t*)&rtcData, sizeof(rtcData));
  ledOff();  // LED spento = sistema pronto
}

// ================= LOOP PRINCIPALE =================
void loop() {
  // Watchdog WiFi - controlla stato connessione
  if (WiFi.status() == WL_CONNECTED) {
    lastWiFiOk = millis();
  } else if (millis() - lastWiFiOk > WIFI_TIMEOUT) {
    debugLog(F("WiFi"), F("WiFi non disponibile > 30min - riavvio"));
    delay(1000);
    ESP.restart();
  }
  
  // Gestione OTA
  ArduinoOTA.handle();
  if (WiFi.status() == WL_CONNECTED) {
  lastWiFiOk = millis();
  }

  // Gestione MQTT
  maintainMqtt();

  // Invio/ritentativi Pushover
  handlePushover();

  // Controllo periodico memoria
  if (millis() - lastHeapCheck > HEAP_CHECK_INTERVAL) {
    lastHeapCheck = millis();
    debugLogF("SYS", "Free Heap: %d bytes", ESP.getFreeHeap());
  }

  // Lettura sensore con debouncing
  int reading = digitalRead(PIN_ALARM);
  
  // Reset timer debounce se stato cambiato
  if (reading != lastState) {
    lastDebounceTime = millis();
  }

  // Elabora solo se stato stabile per debounceDelay
  if ((millis() - lastDebounceTime) > debounceDelay) {
    static int confirmedState = HIGH;
    
    // Cambio di stato confermato
    if (reading != confirmedState) {
      confirmedState = reading;
      
      if (confirmedState == LOW) {
        // ==================== ALLARME SCATTATO ====================
        char oraEvento[50];
        getTimestamp(oraEvento, sizeof(oraEvento));
        
        debugLog(F("ALARM"), F("╔════════════════════════════════════╗"));
        debugLog(F("ALARM"), F("║    🚨 ALLARME ATTIVATO! 🚨       ║"));
        debugLog(F("ALARM"), F("╚════════════════════════════════════╝"));
        debugLogF("ALARM", "Timestamp: %s", oraEvento);
        
        // Pubblica su MQTT
        if (client.connected() && client.publish(mqtt_topic, "1", true)) {
          debugLog(F("MQTT"), F("Stato pubblicato: ALLARME"));
        } else {
          mqttMissedAlarm = true;   // verra' pubblicato alla riconnessione
        }
        
        // LED lampeggiante durante allarme
        ledOn();
        
        // Mette in coda la notifica Pushover (con ritentativi)
        queuePushoverAlert(oraEvento);
        
      } else {
        // ==================== RITORNO A RIPOSO ====================
        debugLog(F("ALARM"), F("Sistema tornato a riposo"));
        
        // Pubblica su MQTT
        if (client.connected()) {
          client.publish(mqtt_topic, "0", true);
          debugLog(F("MQTT"), F("Stato pubblicato: RIPOSO"));
        }


        
        ledOff();
      }
    }
  }
  lastState = reading;
  
  // Yield per evitare watchdog ESP8266
  yield();
}
