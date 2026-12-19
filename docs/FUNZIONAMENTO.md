# Come funziona il firmware (versione A015)

Il firmware è scritto in C++ per Arduino/ESP8266 e si trova in [`firmware/AllarmeOlga/`](../firmware/AllarmeOlga). Questa pagina ne spiega la logica. Per i dettagli di costi, prestazioni stimate e considerazioni generali vedi la [documentazione originale](Documentazione_Progetto_AllarmeOlga.odt).

## Costanti principali

| Costante | Valore | Significato |
|---|---|---|
| `PIN_ALARM` | 4 (D2) | Ingresso del contatto del relè (INPUT_PULLUP: LOW = allarme) |
| `LedLamp` | 2 | LED interno, logica invertita (LOW = acceso) |
| `debounceDelay` | 50 ms | Tempo di stabilità richiesto prima di accettare un cambio di stato |
| `WIFI_TIMEOUT` | 30 min | Riavvio se il WiFi resta assente |
| `WATCHDOG_TIMEOUT` | 3 ore | Riavvio se MQTT (configurato) resta disconnesso |
| `PUSH_RETRY_INTERVAL` | 10 s | Pausa tra due tentativi di invio Pushover |
| `PUSH_EXPIRE_MS` | 10 min | Dopo questo tempo si smette di ritentare l'invio |
| `MQTT_RETRY_INTERVAL` | 5 s | Pausa tra due tentativi di connessione MQTT |
| `NTP_SYNC_TIMEOUT` | 20 | Tentativi da 500 ms (10 s) per sincronizzare l'ora |
| `TZ_INFO` | `CET-1CEST,M3.5.0,M10.5.0/3` | Fuso orario italiano con ora legale automatica |

## Sequenza di avvio (`setup()`)

1. **Contatore di riavvii in memoria RTC.** Ad ogni avvio il contatore aumenta; a fine avvio riuscito torna a 0. Oltre 5 avvii consecutivi senza completare il setup si entra in "modalità SAFE": il contatore viene azzerato, vengono cancellate le credenziali WiFi e il dispositivo si riavvia aprendo il portale `AllarmeOlga_AP` per una nuova configurazione.
2. **GPIO**: ingresso con pull-up, LED acceso durante l'avvio.
3. **Configurazione** da `/config.json` su LittleFS (`setupFileSystem()`); se manca si usano i valori di `segreti.h`.
4. **IP statico** se `static_ip` è valorizzato e tutti i parametri sono validi, altrimenti DHCP.
5. **WiFiManager**: connessione alla rete salvata oppure portale `AllarmeOlga_AP` (timeout 3 minuti). Se i parametri vengono modificati dal portale, sono salvati (`saveConfigFile()`) e il dispositivo si riavvia.
6. **NTP** (`pool.ntp.org`, `time.google.com`) con attesa massima di 10 s.
7. **OTA** con nome host `AllarmeOlga`.
8. **MQTT** (server, porta, keep-alive 60 s, timeout socket 15 s) e **Pushover**.
9. Azzeramento del contatore RTC e LED spento: sistema pronto.

## Ciclo principale (`loop()`)

1. **Watchdog WiFi**: se `WiFi.status()` non è connesso da più di 30 minuti → riavvio.
2. **OTA**: `ArduinoOTA.handle()`.
3. **MQTT** (`maintainMqtt()`): se connesso esegue `client.loop()`; altrimenti ritenta ogni 5 s e, passate 3 ore senza connessione, riavvia. Se il server MQTT non è configurato il watchdog è disattivato. Se un allarme è scattato con il broker offline, viene pubblicato alla riconnessione, prima dello stato attuale del pin.
4. **Pushover** (`handlePushover()`): esegue il primo invio e gli eventuali ritentativi (vedi sotto), senza bloccare il resto del ciclo.
5. **Lettura del pulsante con debounce**: lo stato è accettato solo se stabile per più di 50 ms.
6. **Cambio di stato confermato**:
   - `LOW` → **allarme**: legge l'ora, pubblica `1` su MQTT (retained), accende il LED, mette in coda la notifica Pushover.
   - `HIGH` → **riposo**: pubblica `0` e spegne il LED.
7. `yield()` per lasciare lavorare lo stack WiFi e il watchdog hardware.

## MQTT

- **Client ID**: `AllarmeOlga-<ChipID>`.
- **Topic**: quello configurato (predefinito di esempio `casa/allarmeolga/stato/`). Payload `1` = allarme, `0` = riposo.
- **QoS 1, retained**: Home Assistant riceve l'ultimo stato anche se si riavvia.
- **Last Will**: se il dispositivo sparisce senza disconnettersi, il broker pubblica `offline` sullo stesso topic.
- Alla (ri)connessione il firmware pubblica lo stato attuale del pin.
- Se `mqtt_user` è vuoto la connessione avviene senza autenticazione.

> Nota: il Last Will `offline` finisce sullo stesso topic dello stato. Il sensore binario di Home Assistant, configurato con `payload_on: "1"` e `payload_off: "0"`, non corrisponde né a `on` né a `off`: Home Assistant può registrare un avviso nel log ma non cambia stato.

## Pushover

La notifica viene inviata con:

| Campo | Valore |
|---|---|
| Titolo | `⚠️ ALLARME OLGA` |
| Messaggio | `🚨 Allarme richiesto il:` + data e ora |
| Priorità | **2** (emergenza: richiede conferma, ignora "non disturbare") |
| `retry` / `expire` | 120 s / 600 s (ripete ogni 2 minuti per 10 minuti) |
| Suono | `AllarmeOlga` (personalizzato) |
| Dispositivi | elenco in `push_devices`, vuoto = tutti |

**Ritentativi.** L'allarme mette in coda l'invio (`queuePushoverAlert()`): il primo tentativo parte subito; se fallisce (WiFi o internet assenti, errore del server) si riprova ogni 10 secondi, per un massimo di 10 minuti dall'allarme. Il ciclo principale non viene bloccato tra un tentativo e l'altro (ogni singolo tentativo può durare fino al timeout di 5 s). Se arriva un nuovo allarme mentre ce n'è uno in coda, il nuovo sostituisce il precedente.

La classe `Pushover` (`Pushover.cpp/.h`) apre una connessione HTTPS a `api.pushover.net` in modalità `setInsecure()` (senza verifica del certificato, comune su ESP8266) e invia una POST a `/1/messages.json` con campi codificati in formato URL e intestazione `Content-Type`. Attende la risposta fino al timeout (5 s) e considera riuscito l'invio solo con risposta HTTP 200.

## Funzioni di utilità

| Funzione | Scopo |
|---|---|
| `safeStrCopy()` | Copia stringhe con limite di lunghezza e terminatore sempre presente |
| `getTimestamp()` | Formatta l'ora locale; restituisce "Orario non disponibile" se l'NTP non è sincronizzato |
| `waitForNTPSync()` | Attende l'ora valida (massimo 10 s) |
| `setupFileSystem()` / `saveConfigFile()` | Lettura/scrittura di `/config.json` |
| `maintainMqtt()` | Connessione, ritentativi e watchdog MQTT |
| `setupPushover()` / `sendPushoverAlert()` | Inizializzazione e singolo tentativo di invio (restituisce l'esito) |
| `queuePushoverAlert()` / `handlePushover()` | Coda e ritentativi dell'invio Pushover |

## File di configurazione `/config.json`

```json
{
  "mqtt_server": "192.168.1.30",
  "mqtt_port": "1883",
  "mqtt_user": "utente_mqtt",
  "mqtt_pass": "password_mqtt",
  "mqtt_topic": "casa/allarmeolga/stato/",
  "static_ip": "192.168.1.158",
  "static_gw": "192.168.1.1",
  "static_sn": "255.255.255.0",
  "static_dns": "192.168.1.1",
  "push_token": "API_TOKEN_PUSHOVER",
  "push_user": "USER_KEY_PUSHOVER",
  "push_dev": "telefono_1,telefono_2"
}
```
