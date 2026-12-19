# Cronologia delle modifiche

## A015
- **Licenza**: il repository è distribuito con **GNU GPL 2.0** (non più MIT), perché il firmware incorpora la libreria Pushover distribuita con licenza GPL 2.0; aggiunte le intestazioni di copyright.
- **Correzione modalità SAFE**: il contatore di riavvii viene azzerato prima del riavvio, niente più ciclo infinito.
- **Watchdog MQTT**: disattivato se il server MQTT non è configurato; timeout da 45 minuti a 3 ore.
- **Pushover**: invio non bloccante con ritentativi ogni 10 s per 10 minuti.
- **Libreria Pushover**: timeout realmente applicato, codifica URL dei campi, intestazione `Content-Type`, esito dal codice HTTP, header guard, variabili inizializzate.
- **MQTT**: un allarme scattato con broker offline viene pubblicato alla riconnessione.
- Credenziali spostate in `segreti.h` (escluso da Git); aggiunto `segreti.h.example`.
- Aggiunti README, guide in italiano, file Home Assistant.

## A014
- Versione di produzione senza messaggi di debug (`DEBUG_ENABLE` disattivato).
- Protezione contro i riavvii a ripetizione (contatore in memoria RTC).
- Portale WiFiManager con parametri MQTT e Pushover; configurazione salvata su LittleFS.
- Notifica Pushover di emergenza (priorità 2) a più dispositivi.
