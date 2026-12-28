# Einstellungen

Öffnen Sie **Edit → Preferences**. Ein Kategorienwechsel behält ausstehende Änderungen. **Apply** speichert ohne Schließen, **OK** speichert und schließt, **Cancel** verwirft Änderungen seit dem letzten Apply.

## Allgemein

- **Language:** Wählen Sie die Oberflächensprache und starten Sie Perastage neu.
- **Units:** Wählen Sie Längen- und Gewichtseinheiten. Änderungen gelten sofort.
- **Updates:** **Check on startup (recommended)** prüft höchstens alle 24 Stunden. Erinnerungen für einzelne Versionen lassen sich unterdrücken. **Manual only** deaktiviert Startprüfungen; **Help → Check for Updates** prüft weiterhin auf Anfrage.

Direktinstallationen melden über GitHub nur stabile Haupt- und Nebenversionen. Der Microsoft Store verwaltet Updates seiner Ausgabe. **Hilfe → Nach Updates suchen** öffnet den Store oder bietet bei einem Fehler die offizielle Webseite an.

Wählen Sie unter **Sprache** Italienisch oder brasilianisches Portugiesisch und starten Sie die Anwendung neu, um Oberfläche und Offline-Hilfe umzustellen.

### Cache

Wählen Sie eine Vorgabe, eine eigene Größe in MiB oder Unbegrenzt. Der Standard ist 5 GB. LRU entfernt die am längsten ungenutzten Einträge, FIFO die zuerst erstellten. Beide streben etwa 90 % Belegung an. Zwischenspeichern stoppen bewahrt bestehende Einträge und überspringt Schreibvorgänge über dem Limit. Übernehmen aktiviert auch niedrigere Limits sofort. Warnungen im Protokoll lassen sich deaktivieren.

**General → Cache** zeigt den schreibgeschützten Cache-Pfad und die aktuelle Speicherbelegung. **Open Cache Folder** öffnet den Ordner im Dateimanager. **Clear Cache...** fragt nach Bestätigung und löscht regenerierbare Perastage-Caches sofort, unabhängig von Apply, OK oder Cancel. Geometrie wird bei Bedarf neu erstellt; der GDTF-Katalog wird online erneut heruntergeladen. Konfiguration, Protokolle, Zugangsdaten, Bibliotheken, GDTFs, Verzeichnisse und Projekte bleiben erhalten. Können Dateien nicht gelöscht werden, meldet Perastage den Fehler und aktualisiert die angezeigte Größe. Dauerhafte Caches liegen in `cache/` unter den Anwendungsdaten des Benutzers statt neben Quellressourcen.

## Import

**Rider Import** steuert **Auto patch after import**, automatische Ebenen nach Position oder Scheinwerfertyp sowie LX-Standardhöhen, -positionen und -ränder. Längenfelder verwenden Ihre Einheiten. Siehe [Aus Text erstellen](create-from-text.md).

## Ansicht

### 3D-Ansicht

Wählen Sie die Darstellung und **Performance → Model detail**:

- **Standard** (Vorgabe) bietet einen Ausgleich zwischen Detail und Leistung.
- **Low** vereinfacht große Modelle stärker.
- **High** zeigt alle verfügbaren Originaldetails.

**Use a simplified proxy while navigating** ist unabhängig und standardmäßig deaktiviert. Es vereinfacht nicht ausgewählte Scheinwerfer während schneller Navigation vorübergehend und stellt danach das gewählte Detail wieder her. Änderungen gelten beim nächsten Zeichnen ohne erneutes Öffnen. Quellgeometrie, GDTF-Ressourcen, 2D-Symbole und exportierte Geometrie bleiben unverändert.

### Auswahl und Bewegung

Die Umkehrung der vertikalen 2D-Verschiebung ist standardmäßig aus. Sie betrifft nur das vertikale Verschieben der Ansicht mit der Maus. Zoom und Objektbewegungen bleiben gleich.

Wählen Sie, welche Objekttypen bei Maus-, Console- und Magnet-Transformationen ihre übergeordnete Wurzelgruppe verschieben. Gruppierte Traversen bewegen standardmäßig ihre Gruppe; Scheinwerfer, Stützen/Kettenzüge und Szenenobjekte bewegen sich unabhängig. Direkte Gruppenauswahl bewegt die Gruppe. Tabellenänderungen betreffen nur das bearbeitete Objekt.

**Show anchor references while moving or inserting elements** zeigt kompatible Magnet-Anker beim Verschieben oder Einfügen. Die Hilfslinien gehören weder zur Szene noch zum Export. Änderungen der Bewegungseinstellungen ändern weder die Projekthierarchie noch den Bearbeitungsstatus.

### Fokuspunkte

Die **Automatische Ausrichtung** ist standardmäßig auf **Nur konventionelle
Scheinwerfer** eingestellt. Virtuelle Pan- und Tilt-Kanäle werden unterstützt.
**Alle kompatiblen Scheinwerfer** berücksichtigt auch physische DMX-Achsen.
**Deaktiviert** stellt die ursprüngliche Darstellung wieder her und behält
die Fokuszuordnungen bei.

Die Drehung des gesamten Modells ist standardmäßig deaktiviert. Sie erfordert
eine verlässliche Strahlrichtung und kann auch Montagebauteile drehen.
Physische Bewegungsgrenzen bleiben erhalten.

**Fokuslinien** lassen sich für alle sichtbaren Verknüpfungen, für die
Auswahl oder gar nicht anzeigen. Eine bernsteinfarbene Linie weist auf ein
möglicherweise unerreichbares Ziel hin. Die Linien sind Hilfen in der
Ansicht. Technische Symbole behalten die Montageausrichtung. Die
Objekteigenschaften zeigen den Ausrichtungsstatus und die berechneten Winkel.

MVR und PSTG behalten die ursprünglichen Matrizen, GDTF-Dateien und
Fokusreferenzen. Andere Anwendungen können Fokuspunkte anders auswerten.

## Oberfläche

### Tabellen

Öffne **Einstellungen → Oberfläche → Tabellen** und wähle eine Tabelle.
Markiere die gewünschten Spalten, ändere ihre Reihenfolge mit den
Richtungstasten und gib ihre Breite in logischen Pixeln an. Die Vorschau
zeigt die sichtbaren Spaltenüberschriften. Mindestens eine Spalte bleibt
sichtbar. Bei Ebenen bleibt der Name sichtbar.

Die Auswahl oberhalb der Tabelle wechselt sofort zum gewünschten Profil.
Über das Zahnrad lassen sich Spalten konfigurieren, Profile speichern und
verwalten sowie die Standardeinstellungen wiederherstellen. **Standard**
stellt die ursprüngliche Darstellung wieder her. **Alle** zeigt sämtliche
Spalten und **Wesentlich** bietet eine kompakte Ansicht.

Pro Tabelle können fünf benannte Profile gespeichert werden. Änderungen
erzeugen eine **Benutzerdefinierte** Ansicht. Aktualisiere das Profil,
um es zu ersetzen, oder speichere eine Kopie. Ein Profilwechsel ersetzt
die aktuelle Arbeitsansicht. Beim Zurücksetzen bleiben die gespeicherten
Profile erhalten. Die Einstellungen gelten projektübergreifend. Druck
und CSV behalten ihre eigene Auswahl, einschließlich ausgeblendeter Spalten.

### Tabellen drucken und CSV exportieren

Unter **Datei → Tabelle drucken** oder **CSV exportieren** ist die aktive Tabelle vorausgewählt. Bei einer Tabelle kannst du die Spalten auswählen und sortieren. Mehrere Tabellen enthalten alle Zeilen einschließlich ausgeblendeter Objekte und alle exportierbaren Spalten. **Alle auswählen** umfasst alle sieben Tabellen. Jede beginnt auf einer neuen Druckseite. Wähle für mehrere CSV-Dateien einen Ordner und prüfe, welche Dateien ersetzt werden. Jede Tabelle ergibt eine UTF-8-Datei mit Kommas als Trennzeichen.

## Formate

### GDTF-Ressourcen

GDTF-Einstellungen verwalten Share-Zugangsdaten. Perastage speichert scheinwerferweite Top/Front/Side/Bottom-Symbole automatisch in PSTG. Speichern Sie das Projekt, um erzeugte Symbole und Benutzerüberschreibungen zu behalten; diese werden keine GDTF- oder MVR-Ressourcen. Der Fixture Editor prüft ursprüngliche SVGs pro Model und erhält ihre Bytes und Versätze. Ausdrückliche Änderungen physikalischer Eigenschaften bleiben verfügbar.

### MVR-Import / -Export

**GDTF-Downloadfenster nach Abschluss automatisch schließen** ist standardmäßig deaktiviert, auch bei vorhandenen Installationen. Die Warteschlange zeigt die abschließenden Statusangaben, Farben, Fortschritte und die Zusammenfassung, bis Sie **OK** anklicken oder das Fenster schließen. Danach wird der Import fortgesetzt. Aktivieren Sie die Option, um automatisch fortzufahren. Während des Downloads fordert **Abbrechen** oder die Schließen-Schaltfläche den Abbruch an: abgeschlossene Downloads bleiben erhalten, die übrigen Geräte verwenden die bestehenden Ersatzquellen. Diese Einstellung bleibt nach Neustarts erhalten und ist von den GDTF-Share-Zugangsdaten unabhängig.

**Truss geometry export mode** bietet:

- **Standard MVR representation** (Vorgabe): Importierte Symbolverweise möglichst erhalten.
- **Direct Geometry3D for truss symbols:** Symbolverweise für empfangende Anwendungen mit Bedarf an direkter Geometrie auflösen.

Beide schreiben MVR-1.6-kompatible Ausgaben. Projektspeicherung behält die Standarddarstellung. Importoptionen beschreibt [MVR-Dateien öffnen](opening-mvr-files.md).

Der normale Export verwendet immer kanonisches MVR und entspricht bei gleichem Szenenzustand der `scene.mvr` im PSTG. Für eine alternative Datei aktivieren Sie **Kompatibilitätsexport für diese Datei verwenden** im Exportdialog und wählen die Darstellung. Die gespeicherte Voreinstellung schlägt diese Auswahl vor; sie aktiviert den Kompatibilitätsexport nicht automatisch. Direktes Geometry3D löst die Symbol/Symdef-Verweise der Traversen auf, ohne die Projektszene oder ihre Kennungen zu verändern.
