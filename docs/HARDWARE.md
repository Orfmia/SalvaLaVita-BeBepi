# Hardware

## Componenti

| Componente | Q.tà | Prezzo indicativo | Note |
|---|---|---|---|
| NodeMCU ESP8266 (ESP-12E) | 1 | ~4,50 € | Il firmware è scritto per questa scheda |
| Ricevitore RF 433 MHz con relè (5 V) + 2 telecomandi | 1 | ~7 € | Il ricevitore "impara" i telecomandi e chiude un relè alla pressione |
| Alimentazione 5 V (vedi sotto) | 1 | 3–8 € | Alimentatore USB 5 V 1 A **oppure** modulo Hi-Link HLK-PM01 |
| Cavo micro-USB, cavetti Dupont, contenitore, viti/biadesivo | – | ~5 € | |

Prezzi orientativi (2025), da verificare. Totale hardware: circa 20–25 €.

**Perché 433 MHz?** I telecomandi 433 MHz attraversano bene le pareti di casa e hanno batterie che durano anni. Il ricevitore fa da decodificatore: quando riconosce il telecomando chiude il relè, e l'ESP8266 vede solo un semplice contatto.

## Schema di collegamento

![Schema di collegamento](immagini/schema-collegamento.png)

| Da | A | Note |
|---|---|---|
| Contatto **COM** del relè | **D2 (GPIO4)** NodeMCU | Il pin usa il pull-up interno: nessuna resistenza esterna |
| Contatto **NO** del relè | **GND** NodeMCU | Contatto normalmente aperto: chiuso = allarme |
| Alimentazione **+5 V** | **VIN** NodeMCU **e** ingresso +5 V del ricevitore RF | |
| Alimentazione **GND** | **GND** NodeMCU **e** GND del ricevitore RF | Massa comune |

Logica del firmware: **HIGH** = riposo, **LOW** (contatto chiuso a massa) = allarme. Il LED interno della scheda (GPIO2) resta acceso durante l'avvio e durante l'allarme, spento a sistema pronto.

> Controlla sempre i morsetti del **tuo** ricevitore (serigrafia COM/NO/NC e alimentazione): possono variare tra modelli.

## Alimentazione

Nello schema il circuito è alimentato da un modulo **Hi-Link HLK-PM01** (230 V AC → 5 V DC) che fornisce i 5 V sia al NodeMCU sia al ricevitore RF. In alternativa si può usare un comune alimentatore USB 5 V / 1 A collegato alla micro-USB del NodeMCU, con il ricevitore alimentato dal pin VIN.

> ⚡ **Attenzione, tensione di rete.** Il modulo HLK-PM01 lavora a 230 V: collegalo solo se sai come fare, con l'impianto **scollegato**, dentro un contenitore chiuso e isolato, con fusibile/protezioni adeguate. Nel dubbio usa un alimentatore USB certificato: è più sicuro.

## Montaggio

1. Verifica il funzionamento del ricevitore: premendo il telecomando il relè deve scattare.
2. Collega i fili come in tabella (con alimentazione scollegata).
3. Programma il NodeMCU **prima** di chiuderlo nel contenitore (vedi [INSTALLAZIONE](INSTALLAZIONE.md)).
4. Prova completa (notifica Pushover, MQTT, Home Assistant) e solo poi chiudi il contenitore.
5. Fissa il dispositivo in un punto con buona copertura WiFi e ordinato nei cavi.

## Varianti (non incluse nel firmware)

- **Buzzer locale**: buzzer attivo 5 V su GPIO5 (D1), da attivare nel codice all'invio dell'allarme.
- **Display OLED I²C**: usa SDA/SCL, ma **SDA di default è GPIO4**, lo stesso pin del pulsante. Sposta l'ingresso su un altro pin (es. GPIO12 o GPIO13) e aggiorna `PIN_ALARM`.
- **Batteria di backup**: modulo TP4056 + cella 18650 + convertitore step-up a 5 V per continuare a funzionare durante un blackout (ricorda che serve comunque il router alimentato).
