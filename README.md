# Taster – Firmware (v0.25.10)

Firmware für den Seeed XIAO ESP32-S3 (PlatformIO, Arduino-Framework). Der Taster misst den Zeitpunkt eines Tastendrucks
auf die Mikrosekunde, schickt ihn per WLAN an den Pi (Repository `Stoppuhr`) und zeigt je nach Rolle Start, Bahn oder die Zuordnung an.
Kurze Antworten ohne erkannte Rolle werden eine Sekunde lang abgefangen, damit das Display nicht kurz auf die Buchstabenansicht springt.
Alle Rollen halten ihre Anzeigeabfrage kurz offen und erhalten Laufstatusänderungen sofort; ohne Unterstützung am Pi oder bei Verbindungsfehlern greift die normale Abfrage. Die Laufzeitmessung bleibt davon unberührt.

Ab v0.25.1 zeigt der Taster gültige Start-, Bahn- und Zieleinlauf-Änderungen lokal an, ohne auf die Pi-Antwort zu warten. Eine lokale Vorschau bleibt bestehen, bis ein nach der bestätigten Zustellung gestarteter gültiger Statusabruf eintrifft; bei einer HTTP-4xx-Ablehnung wird sie zurückgenommen. Unvollständige oder ungültige `/api/display`-Antworten ändern weder Rolle noch Laufstatus. Die Offlineanzeige unterscheidet getrenntes WLAN, nicht erreichbaren Pi und eine erreichbare Pi-API mit ungültigem Status. Verbindungsdiagnosen enthalten WLAN-Status, RSSI und HTTP-Ergebnis; Statusleistenänderungen zeichnen nur noch die betreffenden Displayzeilen.
Vollständige Ansichten übertragen ab v0.25.2 wieder den gesamten Bildspeicher; einzelne Aktualisierungen der Statusleiste übertragen weiterhin nur deren Zeilen.
Der DEMOMODUS wird ab v0.25.3 nur in der Ansicht einer zugewiesenen Funktion angezeigt, nicht in der Funktionsauswahl eines unzugewiesenen Tasters.
Ab v0.25.4 bleiben unzugewiesene Taster auch nach einer gültigen Pi-Statusantwort konfigurierbar; die Auswahlansicht ist kleiner gesetzt und nach oben verschoben.
Ab v0.25.5 schaltet bei unzugewiesenen Tastern ein kurzer Druck zur nächsten Funktion; 5 Sekunden Halten merkt die gewählte Funktion vor. Der Dreifachklick zum WLAN-Wechsel bleibt erhalten; seine drei kurzen Tastendrücke schalten zugleich durch die Funktionen.
Ab v0.25.6 wird die Vormerkung direkt beim Erreichen des vollen 5-Sekunden-Ladebalkens ausgelöst. Erfolgreiche Pi-Kontakte können nicht mehr durch einen in der Zukunft liegenden Zeitstempel kurzzeitig als offline erscheinen.
Ab v0.25.7 zeigt der betätigte Start-, Bahn- oder Zieltaster mindestens eine Sekunde „Start“, „Stopp“ oder „Druck“. Die Anzeige bleibt länger, bis eine vollständige lokale oder bestätigte Ansicht vorliegt; im Offlinebetrieb läuft die lokale Zeitmessung weiter. Ein Druckhinweis bestätigt lediglich die Betätigung, nicht die Wertung. Sicherheits- und Fehlermeldungen haben Vorrang.
Ab v0.25.8 erscheint diese Rückmeldung auffällig gelb mit dunkler Schrift; statt „Druck“ steht dort „Signal!“.
Ab v0.25.9 zeigt der Bahntaster vor dem Starter „START!“ mit einem Hinweis auf den noch nicht gestarteten Lauf. Auch in der Startphase erscheint „START!“; bis zur Pi-Antwort ist die Wertung als offen gekennzeichnet. Die Pi-Antwort unterscheidet Startphase und Stopp anhand der tatsächlich eingestellten Sperre. Ein Bahntaster zeigt erst nach einem bestätigenden Statusabruf wieder die Zeitansicht.
Ab v0.25.10 erscheint die Betätigungsanzeige ohne äußeren Rahmen.

Versionsverlauf: [CHANGELOG.md](CHANGELOG.md).

## Hardware

Seeed XIAO ESP32-S3 mit ST7789-Display, AHT20, Taster, Piezo-Buzzer und schaltbarem Akku-Spannungsteiler.
Die verbindliche Pinbelegung steht in [`docs/Programmier_Informationen`](docs/Programmier_Informationen).

Die Akkuspannung wird aus acht gemittelten ADC-Messungen mit dem Faktor `2.382` berechnet, der Prozentwert ist eine Schätzung aus der Zellspannung.
Ab v0.22.2 sind 0 % und 100 % über Pi v0.44.6 zentral für alle Taster einstellbar (Standard 3,30 V und 4,00 V). Ab v0.22.3 wird die ursprüngliche Kennlinie bei 3,30 V und 4,20 V wiederhergestellt. Bei anderen Grenzen werden die Kurvenabschnitte unter und über 70 % angepasst: Der 70-%-Punkt liegt bei 3,95 V, wenn diese Spannung zwischen den Grenzen liegt, sonst in der Mitte des eingestellten Bereichs. Bei Standardgrenzen bleibt die Kennlinie bis 3,95 V erhalten; darüber wird sie bis 4,00 V gestaucht. Wegen der Glättung kann es mehrere Messungen dauern, bis 100 % erscheinen. Das Akkusymbol zeigt ab der eingestellten oberen Grenze voll. Die Spannung wird unverändert an den Pi gemeldet und dort angezeigt. 100 % bedeuten hier nicht, dass die Zelle vollständig geladen ist. Offline gelten bis zur Verbindung die zuletzt empfangenen Werte; nach Neustart gelten bis zur Verbindung die Standardwerte.
Ab v0.22.1 ist der angezeigte und an den Pi gemeldete Prozentwert der Median der letzten fünf gültigen Messungen (alle fünf Sekunden); während der ersten Messungen wird der Median der vorhandenen Werte verwendet. Ab v0.24.9 richtet sich auch das Akkusymbol nach diesem geglätteten Wert: 0 % zeigt keinen Balken, 1–25 % einen, 26–50 % zwei, 51–75 % drei und 76–100 % vier Balken. Nach einer ungültigen Messung beginnt der Filter neu. Die Spannung bleibt ungeglättet. Die Warnung verwendet weiterhin den ungeglätteten Prozentwert; die automatische Abschaltung ab Taster v0.24.2 erfolgt separat bei kritischer Spannung. Für die unverzögerte Prozentwarnung auf dem Pi ist mindestens Pi v0.44.3 nötig. Die Glättung behebt keine tatsächlichen Spannungseinbrüche.
Für die Akkuwarnung bleibt die ursprüngliche Prozentkennlinie erhalten. Der für Warnungen verwendete Rohwert kann deshalb vom angezeigten Prozentwert abweichen; die eingestellten Warnschwellen wirken weiterhin bei denselben Spannungen. Die automatische Abschaltung verwendet dagegen eine eigene Spannungsschwelle.
Der Display-Bildspeicher belegt rund 131 KiB RAM; scheitert das Anlegen, meldet die Firmware `[GFX] ERROR` und überspringt das Zeichnen.
Die Warnschwelle (Standard 10 %) und die kritische Abschaltspannung (Standard 3,30 V) stellt man in der Pi-Oberfläche unter Einstellungen ein; der Taster holt sie über `/api/display`. Die Prozentwarnung beginnt nach drei Messungen unter der Schwelle und bleibt unabhängig von der Abschaltung. Ab v0.24.2 schaltet der Taster erst ab, wenn die gemessene Spannung mindestens 15 s ununterbrochen auf oder unter der Abschaltspannung liegt; 0 V deaktiviert die automatische Abschaltung. Die 0-%-Anzeigeeinstellung ist davon unabhängig. Die Abschaltspannung sollte mit einem Multimeter unter Last abgeglichen werden. Pieptonabstand und Blinkdauer stehen in `src/config.h`.
Zum manuellen Ausschalten den Taster 10 s halten: nach 5 s beginnt eine laute Tonfolge und ein blinkender Countdown; Loslassen bricht ihn ab. Nach 10 s schaltet sich der Taster aus. Meldet die eigene Rolle gerade `running`, wird die Abschaltung gesperrt. Beim Starter bleibt der bestehende 5-s-Langdruck zum Laufabbruch aktiv.

Die Firmware puffert die letzten 24 Diagnoseereignisse im RAM und sendet sie zusammen mit den Vitaldaten an den Pi (Download ab Pi v0.41.6). Der Puffer enthält unter anderem Neustartgrund, WLAN-Verbindungswechsel, Rollenwechsel und Mess-/Netzwerkfehler; er wird beim Neustart zurückgesetzt.

## Bauen und flashen

```text
pio run -e seeed_xiao_esp32s3
pio run -e seeed_xiao_esp32s3 -t upload
```

USB-CDC ist aktiv: `Serial` läuft über den nativen USB-Anschluss. Nach dem ersten Flashen das Board einmal zurücksetzen
und den neu erscheinenden Port nehmen (der Bootloader nutzt evtl. einen anderen COM-Port):

```text
pio device list
pio device monitor -b 115200 --port COMx
```

### Zugangsdaten (`src/secrets.h`)

1. `src/secrets.example.h` nach `src/secrets.h` kopieren (wird nicht hochgeladen) und eintragen:
   `SECRET_WIFI_*` (Koffer-WLAN), `SECRET_WIFI2_*` (Bad-WLAN, optional), `SECRET_PI_IP` (Pi oder `stoppuhr`), optional `SECRET_API_KEY`, `SECRET_NTP_SERVER`.
2. Das WLAN ist versteckt: SSID exakt eintragen, der Taster sucht auf allen Kanälen.
3. Beim Flashen mit `secrets.h` werden die Werte im Flash (NVS) gespeichert und danach von dort gelesen. Bleibt `secrets.h` unverändert,
   bleiben auch vom Pi gesetzte WLAN-Daten erhalten; ändert sich `secrets.h`, gelten wieder deren Werte.
4. Ohne `secrets.h` (z. B. GitHub-Build) baut die Firmware mit Platzhaltern und verbindet sich nur mit bereits gespeicherten Daten.

Der **erste Flash** eines Tasters muss per USB mit `secrets.h` erfolgen. Danach geht alles drahtlos (Update und WLAN-Änderung über den Pi).

## Versionierung

Schema `MAJOR.MINOR.PATCH`, die Version steht in `src/config.h` (`FW_VERSION_*`), im Startbild und im seriellen Monitor.

- **PATCH**: Fehlerkorrekturen, Kalibrierwerte
- **MINOR**: neue Funktionen oder Ansichten, abwärtskompatibel
- **MAJOR**: grundlegende Änderungen (Hardware, Bedienkonzept); `1.0.0` = erste fertige Version

Bei jeder Änderung: Version erhöhen, `CHANGELOG.md` ergänzen, committen und `git tag vX.Y.Z && git push origin vX.Y.Z`.
Der Tag löst den Release-Build aus ([release.yml](.github/workflows/release.yml)); er dauert 2–3 Minuten.

## Update über den Pi (OTA, ab v0.11.0)

Weboberfläche des Pi → Einstellungen → Taster-Firmware → Version wählen → **Auf Taster laden**.

- Der Pi bietet die Datei allen online Tastern an. Der Taster prüft Größe und MD5, schreibt in den zweiten App-Slot und startet neu.
  Das Display zeigt „Update“ mit Fortschritt.
- Nie während eines laufenden Laufs und nur mit leerer Sendewarteschlange.
- Zugangsdaten stehen nicht im Release-Build, sondern kommen aus dem Flash. Versionen vor `v0.11.0` lassen sich nicht per Update installieren;
  ein Zurück auf eine ältere Version geht nur per USB.

## WLAN

Ab v0.21.0 übernimmt der Taster die Einstellung für Bedien- und Bestätigungstöne aus der
Antwort auf seine regelmäßige Vitalmeldung. Bei funktionierender Verbindung erfolgt dies
normalerweise innerhalb von 30 Sekunden; offline bleibt bis zur nächsten erfolgreichen
Meldung der zuletzt empfangene Zustand erhalten. Akku-, Funk-, Abbruch- und Ereigniswarnungen
bleiben hörbar. Nach Wettkampfende schaltet der Pi die normalen Töne wieder ein; ältere
Pi-Versionen ohne diese Einstellung lassen die Töne beim Start eingeschaltet.

### Zwei Netze (Koffer und Bad, ab v0.10.0)

Mit `SECRET_WIFI2_*` kennt der Taster ein zweites WLAN. Ohne Rolle ist er im Koffer-WLAN, mit Wettkampfrolle (oder in Bereitschaft) wechselt er sofort
ins Bad-WLAN, auch wenn es gerade nicht erreichbar ist. Der Info-Taster bleibt im Koffer-WLAN. Ein unzugewiesener Taster kann ab v0.25.0
mit drei kurzen Drücken innerhalb von 800 ms zwischen den WLAN-Profilen wechseln; zugewiesene Rollen behalten ihre automatische WLAN-Wahl.
Die bisherige manuelle WLAN-Wahl am Info-Taster wird dadurch ersetzt.
Bleibt `SECRET_WIFI2_SSID` leer, gibt es nur ein Netz. Aufbau der Pis: `deploy/zwei-pi/README.md` im Stoppuhr-Repository.

### WLAN-Daten vom Pi ändern (ab v0.12.0)

Ändert man Name oder Kennwort in der Oberfläche des Pi, holt der Taster die neuen Daten mit der nächsten Anzeigeabfrage,
speichert sie vor und meldet in den Vitaldaten `wv` = Fassung zurück. Er nutzt weiter die alten Daten. Sobald der Pi sein WLAN umstellt
und die Verbindung abbricht, probiert der Taster abwechselnd alte und neue Daten; klappen die neuen, übernimmt er sie dauerhaft.
Ein Taster, der bei der Änderung ausgeschaltet war, kennt die neuen Daten nicht und muss per USB neu geflasht werden.

### Taster tauschen (Bereitschaft, ab v0.10.2)

Wird ein Taster auf eine belegte Bahn gezogen, zeigt er „Bereit: Bahn N“ und wechselt ins Bad-WLAN. Der erste Tastendruck vor Ort tauscht
die Rollen, sofern kein Lauf läuft. Der Druck zählt nicht als Messung.

## Bedienung am Taster

### Funktionswahl und Betriebsmodus (ab v0.25.0)

Ein Taster ohne zugewiesene Rolle kann direkt am Gerät eingerichtet werden:

- **2 Sekunden halten:** nächste Funktion anzeigen; die Auswahl läuft nach der letzten Funktion von vorn.
- **5 Sekunden halten:** angezeigte Funktion beim Pi vormerken. Bereits belegte Funktionen sind auswählbar.
- **Danach kurz drücken:** die Vormerkung wie bisher übernehmen. Dieser Druck löst keine Zeitmessung aus.
- **Drei kurze Drücke innerhalb von 800 ms:** nur ohne zugewiesene oder vorgemerkte Funktion zwischen den eingerichteten WLAN-Profilen wechseln. Bei zugewiesenen Rollen bleibt die automatische WLAN-Wahl aktiv.

Während des Haltens zeigt das Display die Auswahl und den Fortschritt. Die Dauer wird erst beim Loslassen ausgewertet; ein Fünf-Sekunden-Druck löst daher nicht zusätzlich den Zwei-Sekunden-Wechsel aus. Die Auswahl ist nur im unzugewiesenen Zustand aktiv.

Neue Anlagen beginnen im **Demomodus**. Taster zeigen den Modus auf dem Display und bedienen den Lauf wie gewohnt; abgeschlossene Demoläufe bereiten automatisch den nächsten Testlauf vor. Demoereignisse tragen Modus und Sitzungskennung, damit verspätete Offline-Übertragungen nach einem Moduswechsel nicht als offizielle Zeiten gewertet werden.

Der offizielle Betrieb beginnt erst nach **Wettkampf freigeben** im Pi-Webinterface und der Sicherheitsabfrage. Verbundene Taster quittieren die Freigabe und zeigen zehn Sekunden lang „ACHTUNG / WETTKAMPF FREIGEGEBEN / ZEITMESSUNG AKTIV“; die Zeitmessung bleibt währenddessen bedienbar. Ein beim Übergang offline befindlicher Taster zeigt die Meldung nach dem Wiederverbinden. Nach Wettkampfende startet für den nächsten Wettkampf erneut der Demomodus.

### Ansichten

Ohne Rolle zeigt der Taster die Zuordnung (Akku-Prozent und Buchstabe, untere Leiste mit Temperatur und Luftfeuchte). Mit Rolle:

- **Start** (rot): Kopfzeile „Start“ / „Lauf N“, darunter alle Bahnen des Laufs (links Ziffer, rechts Zeit; `--:--,--` solange die Bahn wartet).
- **Bahn N**: blau = bereit, grün = läuft, grau = gestoppt oder ohne Startkarte; Name, Disziplin, letzte Zeit. Gestoppte Zeiten stehen in Gelb.
- **Info** (ab v0.24.0, Anzeigeupdates ab v0.24.1/Pi v0.45.2): auf der ersten Pi-Seite zuweisbar und im Koffer-WLAN. Kurzes Drücken wechselt zwischen Laufstatus und Vitaldaten beider Pis. Die Statusseite zeigt die Laufzeit groß und die Bahnen farbig (läuft, fertig, bereit oder frei); ab v0.24.3 wird die laufende Zeit flüssiger und nur im Zeitfeld aktualisiert. Ab v0.24.4 bleibt auch die untere Statusleiste bei Messwertänderungen in der zur Ansicht passenden Farbe. Ab v0.24.5 entfallen die Hinweise zum kurzen Tastendruck am unteren Rand. Aktive rote und gelbe Meldungen erscheinen automatisch als Popup und bleiben bis zum Quittieren sichtbar; ab v0.24.8 quittiert ein Halten von mindestens zwei Sekunden die Meldungen beim Loslassen.

Online zeigt die Bahn die Stoppzeit in Gelb, sobald sie vom Pi gemeldet wird. So wird bei einem wegen der
Stopp-Sperre ignorierten Druck keine falsche Stoppzeit angezeigt; die Anzeige kann sich um die Netzwerk- und
Abfragezeit verzögern. Der Tastendruck selbst wird weiterhin sofort gesendet.
Die laufende Uhr rechnet lokal weiter und überträgt nur das Zeitfeld. Namen und Disziplinen unterstützen deutsche Umlaute (UTF-8 vom Pi).
„Wettkampf beenden“ im Pi sendet einen befristeten Abschaltbefehl; der Taster trennt dann die Selbsthaltung (GPIO44) und schaltet sich aus.
Bei Serverausfall zeigen Start-, Bahn- und Zieleinlauf-Taster ab v0.24.10 den Hinweis „Keine Serververbindung / Zeiten folgen spaeter“; angenommene Ereignisse werden gepuffert und nach Wiederherstellung der Verbindung erneut gesendet.

Bei einem Akkustand unterhalb der Warnschwelle (Standard 10 %, einstellbar, 0 = aus) blinkt die Prozentanzeige bzw. das Akkusymbol und der Taster piept regelmäßig weiter, ohne die Tastenfunktion einzuschränken.
Ab v0.24.2 schaltet sich der Taster unabhängig davon bei oder unter der kritischen Spannung (Standard 3,30 V) nach mindestens 15 s über die Selbsthaltung aus. 0 V deaktiviert die automatische Abschaltung.

### Zieleinlauf (ab v0.13.0)

Der Zieleinlauf-Taster zeigt dieselbe Liste wie der Starter (Kopf „Ziel“, violett). Er stoppt keine Bahnen: Zeile n zeigt die Zeit des n-ten Drucks, es gibt so viele Zeilen wie Bahnen im Lauf. Bahnen ordnet der Pi in der Oberfläche zu.

### Starter: Abbruch

Alle Drücke werden beim Drücken verarbeitet und durch einen kurzen Ton quittiert, nicht erst beim Loslassen.
Nach einem angenommenen Druck werden weitere Drücke bei allen Rollen für 300 ms ignoriert. Das gilt auch
offline; ignorierte Drücke piepen nicht und erzeugen kein Ereignis. Zwei echte Drücke innerhalb von 300 ms
werden nicht getrennt erfasst. Andere Signaltöne (z. B. Laufstart oder
Bahnstopp) und das Sekunden-Piepen beim gehaltenen Starter bleiben erhalten.

Ab v0.20.0 umfasst die Netzwerk-Warteschlange 128 Ereignisse. Ist sie voll,
bleiben die alten Ereignisse erhalten; neue werden abgelehnt. Der Taster zeigt dauerhaft eine rote
Warnung, zeigt die Anzahl der noch gespeicherten Ereignisse und piept wiederholt. Ein vom Pi mit HTTP 4xx abgelehnter Druck bleibt ab v0.24.7 zur Prüfung in der Warteschlange, wird nicht automatisch erneut gesendet und blockiert die Zustellung nachfolgender Drücke nicht. Ab v0.22.0
wird die Ablehnung nur noch im Pi-Dashboard ab v0.44.0 angezeigt, nicht auf dem Taster: Sie wird bei der nächsten
erfolgreichen Vitalmeldung übertragen und nach dem Neustart des Tasters bei der nächsten Vitalmeldung zurückgesetzt. Bei einem
offline geschalteten Taster kann die Meldung fehlen oder veraltet sein. Die abgelehnten Ereignisse belegen weiter Plätze
im begrenzten RAM-Puffer; bei häufigen Ablehnungen kann dieser voll werden. Abbruchanfragen und HTTP-409-Duplikate sind
ausgenommen; ein Duplikat gilt als bereits zugestellt. Eine angenommene Zeit bedeutet nicht zwangsläufig eine gewertete Zeit.
Bei einer Warnung den Wettkampf unterbrechen und alle Zeiten prüfen. Abgelehnte Einträge bleiben bis zum Neustart im RAM
und gehen beim Neustart oder Stromverlust verloren; Zeiten daher vorher sichern bzw. klären. Der Queue-Überlauf bleibt
ebenfalls bis zum Neustart bestehen. Ein voller temporärer Zieleinlaufpuffer löst ebenfalls
eine Verlustwarnung aus.
Auch ein Überlauf des Interrupt-Eingangspuffers wird angezeigt. Ein noch nicht synchronisierter
Zeitstempel wird vor dem ersten Sendeversuch festgehalten und bei Wiederholungen nicht neu berechnet.
Ein angefordertes Abschalten wird bei gepufferten Ereignissen oder einer Verlustwarnung zurückgestellt;
der Akku-Schutz schaltet weiterhin wie eingestellt ab und kann dabei RAM-Inhalte verlieren.
Firmware-Updates werden ab v0.20.0 nur ohne zugewiesene/vorgemerkte Rolle und ohne
offene Ereignisse begonnen; ein Tastendruck während des Downloads bricht ihn ab.

Wird der Starter fünf Sekunden gehalten, fordert er den Abbruch des zu diesem Druck gehörenden Versuchs an:
Nach mehr als einer Sekunde Halten erscheint „Achtung Startabbruch“ mit rot/grün wechselndem Hintergrund; beim Halten ertönt ein Piepton pro Sekunde.
Der erste Druck hat schon als Start, Stopp oder Zieleinlauf gewirkt; ein zuvor extern abgerufenes Ergebnis kann nicht
zurückgeholt werden. Die Anzeige unterscheidet „Warte auf Pi“, Bestätigung und Fehler. Erst die Pi-Bestätigung und
das anschließende dreimal lange Piepen bestätigen den Abbruch. Offline wird die Anfrage nachgeliefert; geht der
Puffer verloren oder hat der Pi inzwischen einen anderen Versuch ausgewählt, ist der Abbruch nicht bestätigt.
Der neue Versuch startet erst nach Ablauf der Stopp-Sperre. Der neue Abbruch benötigt Pi v0.41.11; bei älterem Pi
wird er als Fehler angezeigt. Deshalb zuerst den Pi aktualisieren.

### Signaltöne

- Klick (2700 Hz, 100 ms): eigener Tastendruck.
- Dumpfer Ton (1200 Hz, 110 ms): Starter bei jeder gestoppten Bahn. Bahntaster piepen beim Laufstart nicht. Der erste Datensatz nach dem Einschalten piept nicht.
- Dreimal lang (3 × 450 ms, 2400 Hz): Lauf abgebrochen.

## Schnittstelle zum Pi

Nur internes WLAN, keine Cloud. Das Senden läuft in einem eigenen Task (`src/netlink.cpp`), `loop()` blockiert nie.

| Aufruf | Zweck |
|---|---|
| `POST /api/triggers` | Tastendruck: `{"mac":"AA:BB:CC:DD:EE:01","ts":1761290000123,"stopwatch_ms":null,"run_id":null}`; ab v0.25.0 zusätzlich `mode` (`demo`/`official`) und `mode_session_id`, beim Tastendruck erfasst und mit dem Offline-Ereignis gepuffert. |
| `POST /api/abort-run` | Versuch abbrechen und eine neue Version desselben Laufs vorbereiten (vorhandene API). |
| `POST /api/abort-press` | Langdruck des Starters passend zum zugehörigen Tastendruck abbrechen; ab v0.25.0 ebenfalls mit Modus und Sitzungskennung. |
| `POST /api/taster/preselect` | Funktionswahl beim Pi vormerken; der anschließende kurze Druck nutzt die vorhandene Übernahme. |
| `POST /api/mode/ack` | Freigabemeldung mit Sitzungs- und Hinweiskennung bestätigen. |
| `POST /api/taster` | Anmeldung `{"mac","name","mode_protocol":1}`, alle 5 s bis 200, danach alle 60 s; Antwort enthält den Buchstaben `letter` (A–L ab Pi v0.44.8). |
| `POST /api/vitals` | alle 10 s: `{"mac","battery","temp","humidity","vbat","rssi","ssid","fw","uptime_s","clock_ms","clock_synced","clock_sync_age_ms","wv"}`; `ts` setzt der Server |
| `GET /api/display?mac=…` | Rolle, Betriebsmodus, Sitzungskennung und Anzeigedaten (mit Rolle alle 2 s, sonst alle 1 s); enthält auch Update- und WLAN-Angebote. `503 state_busy` beim Laufwechsel wird erneut abgefragt, ohne den letzten gültigen Rollenstatus zu überschreiben. |
| `GET /api/firmware/download?mac=…`, `POST /api/ota-status` | Update-Download und Fehlermeldung |

Der Header `X-Api-Key` wird nur gesendet, wenn ein Schlüssel konfiguriert ist. Der Name des Tasters entsteht aus den letzten drei MAC-Bytes
(`cfg::Net::DEVICE_NAME` überschreibt ihn).

### Verhalten beim Senden

- Retry bei Netzfehler, Timeout und HTTP 5xx mit exponentiellem Backoff. HTTP 409 (`DUPLICATE_TRIGGER`) gilt als zugestellt, andere 4xx werden verworfen.
- Scheitert die Zustellung, bleibt das Event am Queue-Anfang und wird nach `FLUSH_RETRY_MS` erneut versucht; die Reihenfolge bleibt erhalten.
- Der Zeitstempel wird beim Druck festgehalten und erst beim Senden in Epoch-ms umgerechnet, bleibt also auch bei spätem Senden korrekt (sobald die Uhr synchron ist).
- Log (seriell): `[NET] event=<n> attempt=<n> http=<status> action=sent|buffered|retried|dropped`.

### Zeitgenauigkeit

- Der Zeitstempel stammt aus einem Interrupt auf der fallenden Flanke (`esp_timer`, µs), nicht aus `loop()`.
- SNTP gleicht alle 30 s mit dem Pi ab. Nach jeder WLAN-Unterbrechung wird der Synchronisationsstatus zurückgesetzt und SNTP neu gestartet. Der Pi muss ein NTP-Server sein (chrony, `allow` für das Taster-WLAN) und dieselbe Zeitquelle nutzen.
- `clock_synced` und `clock_sync_age_ms` zeigen, ob seit der letzten WLAN-Verbindung eine SNTP-Synchronisierung erfolgreich war und wie lange sie zurückliegt. Diese Bereitschaftsanzeige garantiert keine Genauigkeit von 5 ms; Standard-WLAN-SNTP kann das nicht pauschal gewährleisten.
- Tastendrücke verwenden den SNTP-basierten Epoch-Zeitstempel, der beim Tastendruck erfasst wird. Der Pi korrigiert ihn nicht anhand des Einweg-Versatzes in Vitalmeldungen, da dieser auch WLAN-Laufzeit enthält.

### Konfiguration (`cfg::Net` in `src/config.h`)

| Variable | Default | Bedeutung |
|---|---|---|
| `WIFI_SSID`, `WIFI_PASS`, `WIFI2_*` | aus `secrets.h` | Koffer- und Bad-WLAN (zur Laufzeit aus dem Flash) |
| `PI_HOST` / `PI_PORT` | `SECRET_PI_IP` / 1999 | Pi-IP oder Name; ein Name wird einmal aufgelöst und die IP gemerkt |
| `NTP_SERVER` | `SECRET_PI_IP` | Zeitquelle |
| `DEVICE_MAC` | leer = ESP32-MAC | Geräte-ID |
| `API_KEY` | aus `secrets.h` | optional, als `X-Api-Key` |
| `HTTP_TIMEOUT_MS` | 1000 | Timeout je Request (Long-Poll verwendet einen eigenen Timeout von 2500 ms) |
| `RETRY_COUNT`, `RETRY_BACKOFF_MS` | 3, 100 | Versuche je Zustellung, Start-Backoff (verdoppelt sich) |
| `FLUSH_RETRY_MS` | 500 | Pause nach gescheiterter Zustellung |
| `ENABLE_OFFLINE_QUEUE`, `QUEUE_MAX` | true, 128 | Events im RAM puffern; bei Überlauf bleiben alte Ereignisse erhalten und neue werden mit Warnung abgelehnt |
| `TRIGGER_MIN_INTERVAL_MS` | 300 | Entprellung zusätzlich zur Hardware-Entprellung (40 ms) |

## Projektstruktur

| Datei | Aufgabe |
|---|---|
| `main.cpp` | Hauptschleife, Rollenbedienung und lokale Stoppzeit |
| `manual_setup.*` | Lokale Funktionswahl und WLAN-Dreifachklick für unzugewiesene Taster |
| `config.h` | Pins, Zeiten, Farben, Layout, Version, Akkufaktor |
| `measurements.*` | Temperatur, Luftfeuchte, Akku |
| `display.*` | Display, Bildspeicher, untere Leiste |
| `screens.*` | Ansichten (Splash, Zuordnung, Rollen, Update) |
| `netlink.*` | WLAN, Senden mit Queue, Anmeldung, Anzeigedaten, Update, WLAN-Daten |
| `button.*`, `beep.*` | Taster (Interrupt mit Entprellung), Piezo |

Gezeichnet wird nur über den Bildspeicher (`display.*`), damit nichts flackert.

## Test ohne Pi (Simulation am PC)

Der Taster hängt im Heim-WLAN, der PC spielt den Pi:

1. In `src/secrets.h`: Heim-WLAN, als `SECRET_PI_IP` die IP des PCs (`ipconfig`) und `#define SECRET_NTP_SERVER "pool.ntp.org"`.
2. Test-Server starten: `& 'C:\Users\<name>\.platformio\penv\Scripts\python.exe' tools\mock_pi.py`
3. Windows-Firewall: „Zugriff zulassen“ (privates Netz).
4. Flashen und drücken: im Server-Fenster erscheint z. B. `#1 -> 200 mac=… Tastendruck=11:43:06.123 (vor 41 ms)`.

Fehlerfälle: `--fail-every 3` (jede 3. Anfrage 503), `--offline-s 30` (Server antwortet 30 s nicht; Events werden gepuffert und danach in Reihenfolge nachgesendet).
Zurück zum Pi: `secrets.h` wieder auf den Pi stellen.

## Akku-Messung prüfen

Im seriellen Monitor (115200 Baud) erscheint alle fünf Sekunden eine `[VBAT]`-Zeile mit GPIO, ADC-Rohwert (Min/Max), ADC-Spannung,
Faktor und Akkuspannung. `status=OK` heißt 2,5 bis 4,5 V; `OUT_OF_RANGE` erklärt, warum kein Akkustand erscheint.
Bei `raw=0/0/0` oder `adc=0.000V`: GPIO1 zum Spannungsteiler, Masse und MEAS_EN (GPIO2) prüfen. Zum Gegencheck die Akkuspannung mit dem Multimeter messen.
