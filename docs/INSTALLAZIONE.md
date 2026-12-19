# Guida all'installazione

## 1. Prerequisiti

- Hardware montato come in [HARDWARE.md](HARDWARE.md).
- **Arduino IDE** (1.8 o 2.x).
- Core **ESP8266** (Gestore schede → URL aggiuntivo: `https://arduino.esp8266.com/stable/package_esp8266com_index.json`).
- Librerie (Gestore librerie):
  - **WiFiManager** di tzapu
  - **ArduinoJson** versione **7** (il codice usa `JsonDocument`)
  - **PubSubClient**
  - Già incluse nel core: ESP8266WiFi, ESP8266WebServer, ArduinoOTA, LittleFS.
- Un **broker MQTT** (es. Mosquitto o l'add-on di Home Assistant).
- Un account **[Pushover](https://pushover.net)** con l'app installata sui telefoni dei destinatari.

## 2. Pushover

1. Accedi a pushover.net e annota la tua **User Key**.
2. Crea un'applicazione (*Create an Application/API Token*) e annota l'**API Token**.
3. Annota i **nomi dei dispositivi** (Devices) che devono ricevere l'allarme.
4. (Facoltativo) Il firmware usa il suono personalizzato `AllarmeOlga`: caricalo dal sito Pushover nelle impostazioni dell'applicazione. Se non lo carichi puoi cambiare nel codice `setSound("AllarmeOlga")` con un suono standard, ad esempio `"siren"`.

## 3. Compilazione e caricamento

1. Scarica o clona questo repository.
2. In `firmware/AllarmeOlga/` copia `segreti.h.example` in **`segreti.h`** e inserisci broker MQTT, utente/password, topic, token e user key Pushover, nomi dei dispositivi.
   - Limiti di lunghezza: token e user key 30 caratteri, topic 50, utente e password MQTT 20.
3. Apri `AllarmeOlga.ino` nell'Arduino IDE.
4. Scheda: **NodeMCU 1.0 (ESP-12E Module)**.
5. Per il primo caricamento collega il NodeMCU via USB e carica lo sketch. Gli aggiornamenti successivi si possono fare in OTA (porta di rete `AllarmeOlga`).

I valori di `segreti.h` sono solo quelli *iniziali*. Se esiste già `/config.json` sulla memoria del dispositivo, hanno la precedenza i valori salvati lì.

Per attivare i messaggi di debug sulla seriale (115200 baud) togli il commento a `//#define DEBUG_ENABLE` all'inizio dello sketch. In produzione lasciali disattivati.

## 4. Prima configurazione

1. Alimenta il dispositivo: se non conosce ancora la tua rete WiFi crea l'access point **`AllarmeOlga_AP`** (senza password).
2. Collegati da smartphone o PC: si apre il portale di configurazione (altrimenti vai su `192.168.4.1`).
3. Scegli la rete WiFi, inserisci la password e controlla i campi MQTT e Pushover.
4. Salva: il dispositivo si riavvia e si collega alla rete. Il portale resta attivo per 3 minuti; se nessuno si collega il dispositivo si riavvia e riprova.
5. L'indirizzo IP statico predefinito è `192.168.1.158` (gateway `192.168.1.1`): **modificalo nello sketch** (`static_ip`, `static_gw`, `static_sn`, `static_dns`) in base alla tua rete. Lascia `static_ip` vuoto per usare il DHCP.

## 5. Home Assistant

1. Verifica che l'integrazione **MQTT** sia collegata al tuo broker.
2. Aggiungi il contenuto di [`home-assistant/sensore_mqtt.yaml`](../home-assistant/sensore_mqtt.yaml) a `configuration.yaml`. Il `state_topic` deve essere **identico** al *Topic Stato* del firmware, compresa la `/` finale.
3. Riavvia Home Assistant (o ricarica le entità MQTT): comparirà `binary_sensor.allarme_olga`.
4. Importa [`home-assistant/automazione_allarme_olga.yaml`](../home-assistant/automazione_allarme_olga.yaml) (Automazioni → menu ⋮ → *Modifica in YAML*) e sostituisci `media_player.cucina` con il tuo altoparlante. Per scegliere i telefoni destinatari usa `notify.mobile_app_<nome_telefono>` al posto di `notify.notify`.
5. `tts.google_say` richiede l'integrazione *Google Translate text-to-speech*; con altri servizi TTS adatta l'azione.

## 6. Collaudo

- [ ] Il LED interno si spegne a fine avvio (sistema pronto).
- [ ] Un client MQTT sul topic mostra `0` a riposo.
- [ ] Premendo il telecomando: topic a `1`, notifica Pushover di emergenza sui telefoni, notifica e voce da Home Assistant.
- [ ] Sui telefoni Pushover l'allarme di priorità 2 va **confermato** (*Acknowledge*) per fermare le ripetizioni.
- [ ] Spegni internet o Home Assistant e verifica che l'altro canale funzioni ancora.

**Ripeti la prova periodicamente** (ad esempio una volta al mese) e dopo ogni aggiornamento del router o di Home Assistant.

## Risoluzione dei problemi

| Sintomo | Cosa controllare |
|---|---|
| Non compare `AllarmeOlga_AP` | Il dispositivo è già collegato al WiFi. Per rifare la configurazione ricarica lo sketch dall'IDE con *Tools → Erase Flash → All Flash Contents* (cancella anche `/config.json`). La modalità SAFE (oltre 5 avvii falliti di fila) cancella automaticamente le credenziali WiFi |
| MQTT non si collega | Indirizzo, porta, utente/password; con debug attivo il log riporta il codice di errore `client.state()` |
| Nessuna notifica Pushover | Token e user key, nomi dei dispositivi e rete internet; attiva il debug per vedere l'esito dei tentativi (il firmware ritenta ogni 10 s per 10 minuti) |
| Ora "non disponibile" nel messaggio | La sincronizzazione NTP non è riuscita (internet assente o DNS) |
| Notifiche duplicate o troppo frequenti | Il contatto del relè rimbalza o resta chiuso: verifica il cablaggio e il tempo di impulso del ricevitore |
