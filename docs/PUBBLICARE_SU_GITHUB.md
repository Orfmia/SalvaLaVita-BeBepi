# Pubblicare il progetto su GitHub

> Questa pagina serve solo a te: puoi toglierla dal repository dopo la pubblicazione.

## Prima di tutto: le credenziali

Nella versione originale erano scritti nel codice la **password MQTT**, il **token e la user key Pushover** e i nomi dei telefoni (e nello stesso modo nel documento `.odt`). In questo pacchetto sono stati sostituiti con valori di esempio, ma se quei file sono già stati condivisi, **considerali compromessi**:

1. Pushover: rigenera l'API Token dell'applicazione (e valuta di cambiare la User Key) dal sito pushover.net.
2. Cambia la password dell'utente MQTT sul broker.
3. Crea il tuo `segreti.h` locale con i nuovi valori. Il file è nel `.gitignore`.

## Opzione A: dal sito (più semplice)

1. Su github.com: **New repository** → nome `AllarmeOlga`, pubblico, **senza** README/licenza/.gitignore (sono già nel pacchetto).
2. Nella pagina del repository: **uploading an existing file**, trascina il contenuto della cartella `AllarmeOlga` (comprese le sottocartelle e il file `.gitignore`).
3. **Commit changes**.

## Opzione B: da terminale

```bash
cd AllarmeOlga
git init -b main
git add .
git status          # controlla che NON compaia segreti.h
git commit -m "Prima pubblicazione di AllarmeOlga A014"
git remote add origin https://github.com/TUO_UTENTE/AllarmeOlga.git
git push -u origin main
```

## Dopo la pubblicazione

- Imposta la descrizione e gli argomenti (*topics*): `esp8266`, `home-assistant`, `mqtt`, `pushover`, `arduino`, `domotica`, `assistenza-anziani`.
- **Licenza**: il repository è **GPL 2.0 soltanto** (come la libreria Pushover di ArduinoHannover da cui deriva parte del codice). Se GitHub te lo chiede, scegli *GPL-2.0*, non "GPL-2.0-or-later". Nelle intestazioni di `Pushover.cpp/.h` il copyright è attribuito genericamente agli autori originali perché il repository originale non indica nome e anno: se vuoi, apri una *issue* sul suo repository per chiederglielo.
- Facoltativo: crea una *Release* `A014`.
