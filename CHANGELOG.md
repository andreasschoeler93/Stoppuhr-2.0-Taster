# Versionsverlauf – Taster-Firmware

Die Semver-Historie der modularen Firmware beginnt mit v0.3.0. Davor gab es zwei Demo-Tags:
v0.1 (2026-04-07) enthielt den Display-Sketch, Schaltplan und Programmierhinweise; v0.2 (2026-04-07)
übernahm den Demo-Sketch als `TasterDemo.ino` und entfernte die vorherige Kopie. Diese Tags sind keine
OTA-Firmware-Releases.

Die Tabelle dokumentiert die Versionsstände. Veröffentlichte Firmware-Releases sind als Git-Tag
`vX.Y.Z` markiert. Ab `v0.11.0` erzeugt ein solcher Tag automatisch ein GitHub-Release mit
`firmware.bin`, das der Pi den Tastern anbieten kann. Die Spalte „Pi“ nennt die mindestens nötige
Pi-Software (Repository `Stoppuhr`). Versionsnummern ohne eigenen Versions-Commit (v0.8.7, v0.9.0,
v0.10.4 und v0.10.5) haben keinen eigenen Tag.

Die Datumsangaben beziehen sich auf den jeweiligen Änderungsstand; der Git-Tag oder das Release
kann später erstellt worden sein.

| Version | Änderungsdatum | Pi | Änderung |
|---|---|---|---|
| v0.25.10 | 2026-12-08 | 0.47.1 | Äußeren Rahmen der Betätigungsanzeige entfernen. |
| v0.25.9 | 2026-12-08 | 0.47.1 | Betätigungsanzeige grafisch überarbeitet; Bahntaster zeigen vor dem Starter und in der Startphase „START!“ mit passendem Hinweis. Pi-Antwort unterscheidet Startphase und Stopp unabhängig von der eingestellten Stopp-Sperre. |
| v0.25.8 | 2026-12-08 | 0.47.1 | Betätigungsanzeige mit gelbem Hintergrund und dunkler Schrift hervorheben; allgemeine Rückmeldung als „Signal!“ anzeigen. |
| v0.25.7 | 2026-12-08 | 0.47.1 | Start-, Bahn- und Zieltaster zeigen eine mindestens einsekündige Betätigungsanzeige; der Wechsel zur Zeitansicht wartet auf vollständige lokale oder bestätigte Daten. |
| v0.25.6 | 2026-12-08 | 0.47.1 | Die Funktionsvormerkung wird beim Erreichen des vollen 5-s-Ladebalkens ausgelöst, nicht erst beim Loslassen. Falsche kurze Offlinewechsel nach erfolgreichen Pi-Kontakten durch fehlerhafte Zeitstempel vermeiden. |
| v0.25.5 | 2026-12-08 | 0.47.1 | Bei unzugewiesenen Tastern wechselt ein kurzer Druck die Funktion; 5 s Halten merkt sie vor. Dreifachklick schaltet weiterhin das WLAN um. |
| v0.25.4 | 2026-12-08 | 0.47.1 | Unzugewiesene Taster können nach gültiger Statusabfrage wieder Funktionen auswählen; Auswahlansicht verkleinert und nach oben verschoben. |
| v0.25.3 | 2026-12-08 | 0.47.1 | DEMOMODUS wird nur in der Ansicht einer zugewiesenen Funktion gezeigt; unzugewiesene Taster bleiben in der Funktionsauswahl. |
| v0.25.2 | 2026-12-08 | 0.47.1 | Vollständige Ansichten wieder komplett auf das Display übertragen; reine Statusleistenaktualisierungen bleiben auf deren Zeilen begrenzt. |
| v0.25.1 | 2026-12-07 | 0.47.1 | Lokale Rollenanzeige reagiert direkt auf eingereihte Zeitdrücke und bleibt bis zur gültigen Nachbestätigung stabil. Ungültige Statusantworten werden verworfen; WLAN- und Pi-Erreichbarkeit getrennt diagnostiziert. Offlinehinweis unterscheidet Verbindungszustände; Statusleistenaktualisierungen begrenzen sich auf deren Displayzeilen. |
| v0.25.0 | 2026-12-07 | 0.47.0 | Unzugewiesene Taster lokal per 2-s-/5-s-Halten konfigurieren, WLAN-Profil per Dreifachklick wechseln und Betriebsmodus/Sitzung für offline gepufferte Ereignisse mitführen. Demoanzeige, nicht blockierende Freigabemeldung und deren Bestätigung; die Info-WLAN-Wahl per Langdruck entfällt. |
| v0.24.10 | 2026-12-04 | 0.45.7 | Bei Serverausfall zeigen Start-, Bahn- und Zieleinlauf-Taster den Hinweis „Keine Serververbindung / Zeiten folgen spaeter“; Zeiten und Warnungen bleiben sichtbar. |
| v0.24.9 | 2026-12-01 | 0.45.7 | Das Akkusymbol folgt dem geglätteten Prozentwert; vier Balken entsprechen 1–25, 26–50, 51–75 und 76–100 %. |
| v0.24.8 | 2026-12-01 | 0.45.7 | Info-Taster: 10 Sekunden Halten wechseln dauerhaft zwischen Koffer- und Bad-WLAN; Halten von 2 bis unter 10 Sekunden quittiert Meldungen erst beim Loslassen. WLAN-Wahl per Info-Langdruck ab v0.25.0 durch Dreifachklick am unzugewiesenen Taster ersetzt. |
| v0.24.7 | 2026-11-30 | 0.45.7 | HTTP-4xx-abgelehnte Trigger bleiben zur Prüfung gepuffert, blockieren aber nicht mehr die Zustellung späterer Tastendrücke. |
| v0.24.6 | 2026-11-30 | 0.45.7 | Alle Tasteranzeigen nutzen HTTP-Long-Polling für sofortige Laufstatus-Updates statt bis zu zwei Sekunden auf die nächste Abfrage zu warten. |
| v0.24.5 | 2026-11-30 | 0.45.2 | Info-Taster: die unteren Hinweise „Kurz: weiter“ und „Kurz: Status“ entfernt. |
| v0.24.4 | 2026-11-30 | 0.45.2 | Info-Taster: untere Statusleiste behält bei Messwertänderungen die zum Bildschirm passende Farbe; behebt kurzes hellblaues Aufblitzen. |
| v0.24.3 | 2026-11-30 | 0.45.2 | Info-Taster: laufende Zeitanzeige flüssiger aktualisiert, indem nur das Zeitfeld häufiger neu gezeichnet wird. |
| v0.24.2 | 2026-11-30 | 0.45.3 | Akkuwarnung bleibt prozentbasiert; automatische Abschaltung erfolgt nach mindestens 15 s unter einer separat einstellbaren kritischen Spannung (Standard 3,30 V, 0 = aus). |
| v0.24.1 | 2026-11-30 | 0.45.2 | Info-Taster: Status mit farbigen Bahnzuständen, Vitaldaten beider Pis und rote/gelbe Popup-Meldungen, die bis zum Langdruck-Quittieren sichtbar bleiben. |
| v0.24.0 | 2026-11-30 | 0.45.0 | Neue Info-Rolle: bleibt im Koffer-WLAN, zeigt Status, Meldungen, Vitaldaten und Online-Zähler; kurzes Drücken wechselt die vier Seiten, 2 s Halten quittiert aktive Meldungen. |
| v0.23.1 | 2026-11-27 | 0.44.15 | Bahntaster piepen beim Laufstart nicht mehr; der Ton des Starters bei gestoppten Bahnen bleibt erhalten. |
| v0.23.0 | 2026-11-27 | 0.44.15 | Taster 5 s halten: laute Abschaltwarnung mit blinkendem Countdown; Loslassen bricht ab, nach 10 s schaltet der Taster ab. Während die eigene Rolle läuft, bleibt er eingeschaltet. |
| v0.22.4 | 2026-11-21 | 0.44.8 | Kompatibilitäts- und Dokumentationsversion: unterstützt die vom Pi vergebenen Tasterbuchstaben A–L; keine Änderung am Tasterverhalten. |
| v0.22.3 | 2026-11-18 | 0.44.6 | Fehler der Akkuanzeige bei eingestellter 100-%-Grenze 4,20 V korrigieren; die ursprüngliche Kennlinie wird bei 3,30–4,20 V wieder verwendet. Warnung und Abschaltung bleiben unverändert. |
| v0.22.2 | 2026-11-17 | 0.44.6 | Grenzen der Akkuanzeige über den Pi einstellbar (Standard 3,30 V und 4,00 V). Warnung und Abschaltung behalten die bisherige Kennlinie; die Spannung bleibt unverändert. |
| v0.22.1 | 2026-11-16 | 0.44.3 | Prozentanzeige und Prozentverlauf mit Median der letzten fünf gültigen Messungen glätten. Akkuspannung, Akkusymbol und Akkuschutz bleiben ungeglättet; Pi erhält separaten Roh-Prozentwert für Warnungen. |
| v0.22.0 | 2026-11-16 | 0.44.0 | HTTP-4xx-Ablehnungen und der aktuelle Pufferstatus werden über Vitaldaten im Pi-Dashboard angezeigt statt am Taster. Ein abgelehnter Druck bleibt im Puffer; bei Offline-Tastern kann die Meldung fehlen oder veraltet sein. |
| v0.21.0 | 2026-11-16 | 0.43.0 | Bedien- und Bestätigungstöne über den Pi schaltbar; Akku-, Funk-, Abbruch- und Ereigniswarnungen bleiben hörbar. Übernahme über die Vitalmeldung; Offline-Taster aktualisieren sich nach Wiederverbindung. |
| v0.20.0 | 2026-11-16 | 0.42.0 | Größerer Ereignispuffer, Warnung bei Überlauf oder abgelehntem Druck, stabile Zeitstempel bei Wiederholungen und Schutz offener Ereignisse vor Abschaltung und Firmware-Update. Puffer bleibt flüchtig; echte Hardware- und Ausfalltests stehen aus. |
| v0.19.8 | 2026-11-15 | 0.41.23 | Starter-Anzeigestatus per HTTP-Long-Poll sofort vom Pi übernehmen; bei Fehlern und älteren Pi-Versionen bleibt die bisherige Abfrage aktiv. Messzeitstempel und Trigger-Senden unverändert. |
| v0.19.7 | 2026-11-14 | 0.41.20 | Anzeigedaten mit Rolle nur noch alle zwei Sekunden abfragen (ohne Rolle weiter jede Sekunde); nach erfolgreich gesendeten Tastendrücken weiterhin sofort aktualisieren. |
| v0.19.6 | 2026-11-14 | 0.41.20 | Kurze Antworten ohne Rolle werden bis zu einer Sekunde abgefangen, damit die Tasteranzeige nicht kurz zur Buchstabenansicht wechselt. |
| v0.19.5 | 2026-11-14 | 0.41.17 | Meldet erfolgreiche SNTP-Synchronisierung und deren Alter; setzt den Status bei WLAN-Wechsel zurück und startet SNTP neu. Zeitstempel werden vom Pi nicht mehr anhand der Vitaldaten-Empfangszeit korrigiert. |
| v0.19.4 | 2026-11-12 | 0.41.11 | Mindestabstand für alle Rollen 300 ms. Starter-Abbruchwarnung erst nach mehr als einer Sekunde Halten; online zeigt die Bahn nur vom Pi bestätigte Stoppzeiten statt einer möglicherweise falschen lokalen Stoppzeit. |
| v0.19.3 | 2026-11-12 | 0.41.11 | Tastendrücke: 1 s Mindestabstand für Bahn und normalen Starter, 300 ms für Zieleinlauf und kombinierte Starter-/Zieleinlaufrolle; verworfene Drücke piepen nicht. |
| v0.19.2 | 2026-11-12 | 0.41.11 | Tastendruck und Quittung sofort; Starter-Langdruck nach 5 s mit Warnanzeige und wiederholtem Ton. Abbruch wird dem auslösenden Druck zugeordnet und erst nach Pi-Bestätigung bestätigt. |
| v0.19.1 | 2026-11-12 | 0.41.6 | Diagnose-Ringpuffer für Start, WLAN, Rollenwechsel, Messfehler und Netzwerkfehler; der Pi übernimmt die letzten 24 Meldungen je Taster. |
| v0.19.0 | 2026-11-05 | 0.34.0 | Starter mit Zieleinlauf offline: zeigt so viele Uhren wie Bahnen; der erste Druck startet (wird gesendet), jeder weitere stoppt die nächste Uhr. Sind alle gestoppt, ist der nächste Druck der Start des nächsten Laufs. Starter ohne Zieleinlauf bleibt Start/Stopp. |
| v0.18.0 | 2026-11-05 | 0.33.0 | Ziel-Taster offline: so viele Uhren wie die höchste Bahn im Wettkampf. Der erste Druck startet alle Uhren (zählt nicht als Zieleinlauf und wird nicht gesendet), jeder weitere Druck stoppt die nächste Uhr und wird als Zieleinlauf nachgeliefert. Eine schon laufende Uhr zählt nahtlos weiter. |
| v0.17.0 | 2026-11-05 | 0.32.0 | Pi-Ausfall: Der Zeitstempel eines Drucks wird beim Druck festgehalten und nicht erst beim Senden berechnet (ein Zeitsprung der Taster-Uhr nach Pi-Neustart verschob sonst gespeicherte Stopps). Ohne Antwort vom Pi (3 s) zeigen Start, Bahn und Ziel „Offline“ mit einer lokalen Stoppuhr: Eine laufende Uhr zählt nahtlos weiter, sonst startet der erste Druck die Uhr und der nächste (frühestens nach 5 s) stoppt sie; beim Ziel steht die Zahl der Zeitnahmen. Der Starter bestätigt den Start mit „Start Lauf N“ (Lauf nach der Zählung des Pi, auch für den folgenden Lauf), zeigt die Laufzeit und „Start gesendet, Pi offline“; ein zweiter Druck (ab 1,5 s) beendet den Lauf wie am Pi. Die Zeiten werden weiter über die Warteschlange nachgeliefert und vom Pi berechnet. |
| v0.16.0 | 2026-11-03 | 0.15.0 | WLAN-Neuverbindung bei Trennung alle 5 s (jeder Versuch wird seriell protokolliert). Akkuwarnung erst nach drei aufeinanderfolgenden Messungen unter der Schwelle; Entwarnung nach drei Messungen mindestens 2 Prozentpunkte darüber. Die Abschaltzeit zählt nur bei Messungen unter der Schwelle und wird bei Erholung zurückgesetzt. |
| v0.15.1 | 2026-11-02 | 0.16.0 | WLAN-Wiederverbindung robuster: Ohne Empfang werden die Verbindungsversuche seltener (Abstand wächst von 5 s auf 20 s) statt dauerhaft alle 5 s neu zu scannen. Das entlastet Akku und Speicher (ab v0.16.0 wieder fester 5-s-Takt). Der Reset-Grund wird beim Start im Serial-Monitor ausgegeben. |
| v0.15.0 | 2026-10-30 | 0.16.0 | Funktest: Der Pi kann einen Taster in die Rolle „range“ schalten. Das Display zeigt dann die WLAN-Signalstärke (dBm) mit Ampelfarbe und Balken, bei kritischem Signal oder ohne WLAN piept der Taster einmal pro Sekunde. Tastendrücke werden verworfen. |
| v0.14.0 | 2026-10-30 | 0.15.0 | Akkuwarnung: ab einstellbarem Akkustand (Standard 10 %) blinkt die Akkuanzeige und der Taster piept alle 5 s, bleibt aber voll bedienbar. Nach einstellbarer Zeit unter der Schwelle (Standard 5 min) schaltet er sich ab. Beide Werte stellt man in der Pi-Oberfläche ein (Einstellungen; 0 = aus), der Taster holt sie über `/api/display`. |
| v0.13.1 | 2026-10-30 | 0.13.2 | Zieleinlauf-Taster nimmt schnelle Druckfolgen an: Tastendrücke werden in einem Puffer (16) gesammelt und alle sofort gesendet, kein Druck geht mehr verloren. |
| v0.13.0 | 2026-10-30 | 0.13.1 | Neue Rolle Zieleinlauf: gleiche Ansicht wie der Starter (Kopf „Ziel“, violetter Hintergrund). Zeile n zeigt die Zeit des n-ten Zieleinlauf-Drucks, die Zeilenzahl entspricht den Bahnen des Laufs. Zuordnungsbild „Bereit: Ziel“. |
| v0.12.6 | 2026-10-29 | 0.8.0 | Akkusymbol in der unteren Leiste größer (28 × 14 statt 20 × 10 Pixel). |
| v0.12.5 | 2026-10-29 | 0.8.0 | Zuordnungsbild: Text „Taste: Starter“ entfernt (nur bei Bereitschaft bleibt „Bereit: …“). |
| v0.12.4 | 2026-10-29 | 0.8.0 | Tastendruck-Klick wieder wie in v0.12.2: 2700 Hz, 100 ms (klang besser als 4000 Hz). |
| v0.12.3 | 2026-10-29 | 0.8.0 | Tastendruck-Klick heller: 4000 Hz (Resonanz vieler Piezo-Summer), 120 ms, 50 % Tastverhältnis (Maximum). |
| v0.12.2 | 2026-10-29 | 0.8.0 | Tastendruck-Klick: ein einzelner Ton mit 2700 Hz (Resonanz kleiner Piezos), 100 ms. Ersetzt die Tonfolge aus v0.12.1. |
| v0.12.1 | 2026-10-29 | 0.8.0 | Lauterer Tastendruck-Klick: 120 ms lang, läuft über 2700/3400/4200 Hz, damit die Resonanz des Piezos getroffen wird. |
| v0.12.0 | 2026-10-29 | 0.8.0 | WLAN-Name und -Kennwort kommen vom Pi (Einstellungen). Neue Daten werden vorgemerkt, bestätigt und bei Bedarf übernommen. Gespeicherte Daten bleiben beim Neustart erhalten, solange `secrets.h` gleich bleibt. |
| v0.11.1 | 2026-10-28 | 0.7.0 | Nur Versionsnummer (Test des Updates über den Pi). |
| v0.11.0 | 2026-10-28 | 0.7.0 | Update über den Pi (OTA) mit Fortschritt auf dem Display. Zugangsdaten im Flash (NVS). Release-Build bei Tag. |
| v0.10.6 | 2026-10-28 | 0.6.3 | Schnellere Stoppanzeige (lokale Zeit sofort in Gelb, bis der Pi sie bestätigt). Dreimal langes Piepen beim Abbruch eines Laufs. Anmeldung und Vitaldaten in eigenem Task, kürzere Wiederholzeiten. |
| v0.10.3 | 2026-10-28 | 0.6.2 | Hinweis „Bereit“ weiter oben. |
| v0.10.2 | 2026-10-28 | 0.6.2 | Taster tauschen: Anzeige „Bereit: Bahn N“. |
| v0.10.1 | 2026-10-28 | 0.6.1 | WLAN-Name in den Vitaldaten. |
| v0.10.0 | 2026-10-28 | 0.6.0 | Zwei WLANs: Koffer und Bad, Wechsel nach Rolle. |
| v0.9.1 | 2026-10-28 | 0.5.1 | Langer Druck am Starter bricht den Lauf ab und bereitet eine Wiederholung vor. |
| v0.8.8 | 2026-10-28 | 0.5.1 | Abschaltbefehl vom Pi („Wettkampf beenden“). |
| v0.8.6 | 2026-10-27 | | WLAN-Debug-Ausgabe, WPA/WPA2 akzeptieren. |
| v0.8.5 | 2026-10-27 | | Schnellere Anzeige: eigener Abfrage-Task, Pi-Name nur einmal auflösen, WLAN ohne Energiesparen. |
| v0.8.4 | 2026-10-26 | | Gestoppte Zeit in Gelb. |
| v0.8.3 | 2026-10-26 | | Dumpfer Ton bei Laufstart und gestoppter Bahn. |
| v0.8.2 | 2026-10-26 | | Zeitstempel per Interrupt in µs, SNTP alle 30 s. |
| v0.8.1 | 2026-10-26 | | Starter zeigt alle Bahnen mit Zeiten. |
| v0.8.0 | 2026-10-26 | | Rollenansichten Start und Bahn. |
| v0.7.1 | 2026-10-26 | | Uhrzeit des Tasters in den Vitaldaten. |
| v0.7.0 | 2026-10-26 | | Buchstabe vom Server anzeigen. |
| v0.6.2 | 2026-10-26 | | Anmeldung am Server, Vitaldaten. |
| v0.5.0 | 2026-10-24 | | WLAN-Client mit Wiederholung und Warteschlange. |
| v0.4.1 | 2026-10-24 | | Entladekurve für 18650-Zellen. |
| v0.4.0 | 2026-10-24 | | Firmware in Module aufgeteilt. |
| v0.3.0 | 2026-10-24 | | Bildspeicher-Zeichnen, Versionsanzeige, Akkufaktor. |
