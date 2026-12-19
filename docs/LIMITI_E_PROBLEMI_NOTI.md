# Limiti, sicurezza e problemi noti

Queste note nascono da una rilettura del codice (A014, poi corretta nella A015). Non sono state tutte verificate sull'hardware: se le riscontri nella pratica, apri una *issue*.

## Cosa NON è questo sistema

- Non è un dispositivo medico né un servizio di teleassistenza: non c'è centrale operativa, né monitoraggio dello stato di salute o del dispositivo.
- Non segnala il proprio guasto: se manca corrente, WiFi o internet, o se la batteria del telecomando è scarica, **nessuno viene avvisato**. Fai una prova periodica e cambia le batterie del telecomando con regolarità.
- Le cifre di latenza, affidabilità e costi nella documentazione originale sono **stime**, non misure.

## Sicurezza

| Tema | Stato attuale | Miglioria suggerita |
|---|---|---|
| MQTT | Porta 1883 senza cifratura | Usare la rete locale protetta; in alternativa TLS (8883) |
| OTA | Nessuna password | Aggiungere `ArduinoOTA.setPassword(...)` |
| Portale WiFiManager | AP `AllarmeOlga_AP` aperto; nel modulo compaiono i valori salvati (anche password e token) | Proteggere l'AP con password (riga già presente, commentata, nello sketch) |
| Pushover | `setInsecure()`: il certificato del server non è verificato | Usare `setFingerprint`/certificato radice se vuoi proteggerti da attacchi sulla rete |
| Credenziali | Parte dei default in `segreti.h` | Non pubblicare mai `segreti.h` né `config.json` |

## Problemi della A014 risolti nella A015

| Problema | Soluzione |
|---|---|
| **Modalità SAFE**: il contatore RTC non veniva azzerato prima del riavvio, quindi il dispositivo restava in un ciclo di reset del WiFi fino allo spegnimento | Il contatore viene azzerato e riscritto in RTC prima di `resetSettings()` e del riavvio |
| **Riavvii ogni 45 minuti** con broker MQTT assente o non configurato | Watchdog disattivato se il server MQTT è vuoto; timeout portato a 3 ore |
| **Pushover: un solo tentativo bloccante** | Invio in coda con ritentativi ogni 10 s per 10 minuti, senza bloccare il ciclo principale |
| **Timeout Pushover mai applicato** (aritmetica senza segno), campi non codificati, nessun `Content-Type` | Attesa con timeout reale di 5 s, codifica URL, intestazione corretta, esito basato sul codice HTTP 200; variabili inizializzate |
| **Allarme breve perso con MQTT offline** | L'allarme viene ricordato e pubblicato alla riconnessione |
| Testo di debug `v.A013` | Corretto |

> Le correzioni derivano dalla lettura del codice e non sono state provate su tutti gli scenari reali (es. broker spento, internet assente, pressioni ripetute): **fai le prove** descritte in [INSTALLAZIONE](INSTALLAZIONE.md#6-collaudo) dopo ogni aggiornamento.

## Limiti ancora presenti nella A015

- **Un tentativo può durare fino a 5 secondi** e blocca il ciclo in quel momento (OTA e MQTT restano fermi per quel tempo). Con internet assente lo stesso accade ogni 10 secondi per 10 minuti, senza perdere però la lettura del pulsante in modo permanente.
- **Se Pushover non è raggiungibile per più di 10 minuti** la notifica viene abbandonata (resta il canale MQTT).
- **Riavvio con contatto già chiuso**: se il dispositivo si avvia mentre il contatto del relè è chiuso (es. tasto bloccato), l'allarme viene inviato all'avvio.
- Il Last Will `offline` usa lo stesso topic dello stato (vedi [FUNZIONAMENTO](FUNZIONAMENTO.md#mqtt)).

## Origine della libreria Pushover

`Pushover.cpp/.h` derivano dalla libreria **Pushover** di *ArduinoHannover* (<https://github.com/ArduinoHannover/Pushover>, "Pushover Library for ESP8266"), distribuita con licenza **GNU GPL versione 2**. Il file `LICENSE` del repository originale contiene il testo standard della GPL v2 e non indica un nome di copyright né la clausola "o versioni successive": per questo questo progetto usa la GPL **2.0 soltanto**.

Modifiche apportate: aggiunti `setToken()` e `setUser()`, riscritto `send()` (timeout, codifica URL, `Content-Type`, esito dal codice HTTP), aggiunti header guard e inizializzazioni.

**Conseguenze della licenza**
- I file modificati riportano le indicazioni sull'origine e sulle modifiche (già presenti nelle intestazioni).
- Il firmware completo incorpora la libreria ed è quindi distribuito con licenza GPL 2.0 (per questo il repository non usa la MIT) e il codice sorgente va messo a disposizione di chi riceve il firmware.
- Se usi il firmware solo per te, gli obblighi scattano solo se lo distribuisci.
