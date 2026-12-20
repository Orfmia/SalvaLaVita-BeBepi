# 🚨 Allarme Nonna Olga

*Versione firmware attuale: **A015** — vedi [CHANGELOG](CHANGELOG.md).*

**Pulsante di emergenza wireless per persone che hanno bisogno di assistenza, basato su ESP8266, Pushover, MQTT e Home Assistant.**

Quando la nonnina in difficoltà preme il telecomando, i familiari ricevono subito una notifica di emergenza sul telefono (anche con la suoneria in silenzioso) e, se è presente Home Assistant, un annuncio vocale in casa.

![Il dispositivo assemblato: ricevitore RF con relè, NodeMCU e telecomando](docs/immagini/foto-dispositivo.png)

> ⚠️ **Avvertenza importante.** AllarmeNonna è un progetto amatoriale, pensato come *ausilio* alla sicurezza. **Non è un dispositivo medico certificato** e non sostituisce servizi di teleassistenza o di emergenza professionali. Vedi [Limiti e sicurezza](#limiti-e-sicurezza).

---

## Come funziona

![Il dispositivo assemblato: ricevitore RF con relè, NodeMCU e telecomando](docs/immagini/SalvaLaVita_BeBepi4.jpeg)

```
[Telecomando 433 MHz] → [Ricevitore RF con relè] → [ESP8266 (NodeMCU)]
                                                         │
                         ┌───────────────────────────────┴──────────────┐
                         ▼                                              ▼
                  [Pushover (cloud)]                           [Broker MQTT locale]
                         │                                              │
              [Smartphone dei familiari]                       [Home Assistant]
              notifica priorità "emergenza"                     ├─ notifica app Companion
                                                                └─ annuncio vocale (TTS)
```

1. L'anziano preme il pulsante del telecomando RF 433 MHz.
2. Il ricevitore chiude il contatto del suo relè.
   Telecomando e ricevitore possono essere acquistati per meno di 10€ su Aliexpress Amazon ecc.
   ![Telecomandi e ricevitore RF con relè](docs/immagini/Telecomando_E_Ricevitore.png)
4. L'ESP8266 rileva il contatto sul pin **GPIO4 (D2)**, lo filtra (debounce 50 ms) e legge l'ora via NTP.
5. Invia una notifica **Pushover con priorità 2 (emergenza)**: viene ripetuta ogni 2 minuti fino a conferma, per 10 minuti al massimo. Se l'invio fallisce (es. internet momentaneamente assente) il firmware ritenta ogni 10 secondi per 10 minuti.
6. Pubblica `1` sul topic MQTT (e `0` al ritorno a riposo), con messaggio *retained*. Se il broker è offline, l'allarme viene pubblicato appena torna raggiungibile.
7. Home Assistant vede il sensore passare a `on` e lancia l'automazione (notifica + voce).

I due canali sono indipendenti: se internet non funziona l'allarme arriva comunque tramite MQTT/Home Assistant in rete locale; se Home Assistant è spento arriva comunque Pushover.

## Caratteristiche

- **Configurazione senza ricompilare**: al primo avvio (o se il WiFi non è raggiungibile) crea l'access point `AllarmeOlga_AP` con un portale web per WiFi, MQTT e Pushover. I parametri sono salvati su LittleFS (`/config.json`).
- **Notifica di emergenza** Pushover a più dispositivi, con timestamp italiano (`GG/MM/AAAA alle HH:MM:SS`, ora legale gestita automaticamente).
- **MQTT** con autenticazione opzionale, QoS 1, messaggio retained e *Last Will* `offline`.
- **Resilienza**: riavvio automatico se il WiFi manca da oltre 30 minuti o se MQTT (configurato) manca da oltre 3 ore; ritentativi automatici dell'invio Pushover; protezione contro i riavvii a ripetizione tramite contatore in memoria RTC e modalità SAFE.
- **Aggiornamento OTA** via rete locale (nome host `AllarmeOlga`).
- **Costo contenuto**: circa 20–25 € di hardware (prezzi indicativi) e nessun abbonamento. Pushover richiede una licenza una tantum per piattaforma dopo il periodo di prova (controlla il prezzo attuale sul sito).

## Struttura del repository

| Percorso | Contenuto |
|---|---|
| [`firmware/AllarmeOlga/`](firmware/AllarmeOlga) | Sketch Arduino (`.ino`), libreria Pushover locale, modello `segreti.h.example` |
| [`home-assistant/`](home-assistant) | Sensore MQTT e automazione pronti da importare |
| [`docs/INSTALLAZIONE.md`](docs/INSTALLAZIONE.md) | Guida passo-passo: hardware, flash, configurazione, test |
| [`docs/HARDWARE.md`](docs/HARDWARE.md) | Componenti, schema di collegamento, varianti |
| [`docs/FUNZIONAMENTO.md`](docs/FUNZIONAMENTO.md) | Spiegazione del firmware, funzione per funzione |
| [`docs/LIMITI_E_PROBLEMI_NOTI.md`](docs/LIMITI_E_PROBLEMI_NOTI.md) | Sicurezza, limiti e migliorie suggerite |
| [`docs/Documentazione_Progetto_AllarmeOlga.odt`](docs/Documentazione_Progetto_AllarmeOlga.odt) | Documentazione tecnica originale (riferita alla A014): analisi costi, prestazioni stimate, ecc. Per il firmware A015 fanno fede le pagine in `docs/` |

## Avvio rapido

1. Monta l'hardware seguendo [`docs/HARDWARE.md`](docs/HARDWARE.md).
2. Nell'Arduino IDE installa il core **ESP8266** e le librerie: *WiFiManager* (tzapu), *ArduinoJson* (v7), *PubSubClient*.
3. Copia `firmware/AllarmeOlga/segreti.h.example` in `segreti.h` e inserisci i tuoi dati (il file **non** viene pubblicato).
4. Scheda: **NodeMCU 1.0 (ESP-12E Module)**. Compila e carica.
5. Collegati al WiFi `AllarmeOlga_AP`, scegli la tua rete e controlla i parametri MQTT e Pushover.
6. Aggiungi in Home Assistant i file di [`home-assistant/`](home-assistant), poi prova a premere il telecomando.

Tutti i dettagli in [`docs/INSTALLAZIONE.md`](docs/INSTALLAZIONE.md).

## Limiti e sicurezza

- Se il dispositivo, il router o internet sono fuori uso, **nessuno viene avvisato**. Per una persona fragile valuta sempre un sistema certificato e verifica periodicamente il funzionamento con una prova.
- MQTT sulla porta 1883 non è cifrato e l'aggiornamento OTA non ha password: adatto a una rete domestica protetta, da rafforzare altrimenti.
- Se alimenti il circuito dalla rete a 230 V (modulo Hi-Link) il cablaggio va eseguito con cura o da una persona esperta, in un contenitore chiuso e isolato.

Elenco completo in [`docs/LIMITI_E_PROBLEMI_NOTI.md`](docs/LIMITI_E_PROBLEMI_NOTI.md).

## Contributi

Segnalazioni e miglioramenti sono benvenuti: apri una *issue* o una *pull request*. Non pubblicare mai password, token Pushover o chiavi personali.

## Licenza

Rilasciato con licenza [GNU GPL versione 2](LICENSE) © 2025 Giuseppe Mian.

l firmware include Pushover.cpp/.h, derivati dalla libreria [Pushover di ArduinoHannover](https://github.com/ArduinoHannover/Pushover), distribuita con licenza GPL 2.0 e adattata per questo progetto  (vedi [note](docs/LIMITI_E_PROBLEMI_NOTI.md#origine-della-libreria-pushover)). Poiché il firmware completo la incorpora, l'intero progetto è distribuito con licenza GPL 2.0. Le altre librerie usate (WiFiManager, ArduinoJson, PubSubClient) non fanno parte del repository. Le altre librerie usate (WiFiManager, ArduinoJson, PubSubClient) non fanno parte del repository.

---

*«La tecnologia al servizio delle persone, non le persone al servizio della tecnologia.»*
