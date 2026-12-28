# MVR-Dateien öffnen

Nach dem MVR-Import zeigt **Details** die Meldungen des nach Code gruppierten Berichts. Bei behebbaren Problemen kannst du weiterarbeiten. Ein schwerer Fehler stoppt den Import und erhält die bisherige Szene. Gleichnamige Ebenen unterscheiden sich durch ihre UUID.

Bei fehlenden Profilen kann ein provisorischer Würfel die ursprüngliche Referenz, den Modus und die Adressen erhalten. Der DMX-Kanalbedarf ist unbekannt. Prüfen Sie offene Modi in der Downloadliste vor dem Patchen.

## Öffnen oder importieren

Wählen Sie **File → Import MVR...** und dann:

- **Open as new project**, um die Szene nach den üblichen Prüfungen auf ungespeicherte Änderungen zu ersetzen.
- **Merge into current project**, um Inhalte hinzuzufügen und Ihre bisherige Arbeit zu behalten.

Eine beim Start oder über eine unterstützte Dateizuordnung direkt geöffnete `.mvr`-Datei wird als neues Projekt geladen. Ein Abbruch der Importauswahl lässt das aktuelle Projekt unverändert.

Prüfen Sie die importierte Szene in [2D/3D](views.md) und in den Tabellen Fixtures, Trusses, Supports und Objects. Mit dem [Inspektor](inspector.md) können Sie ein Paket ohne Import untersuchen.

## Dateien in eine Szenenansicht ziehen

Ziehen Sie Dateien aus dem Dateimanager in die **2D-Ansicht** oder **3D-Ansicht**.

- **3DS / GLB / OBJ** Legen Sie Modelle getrennt von anderen Dateien ab. Bestätigen Sie jede Platzierung in der Zielansicht. Das Projekt kopiert lokale Ressourcen und konvertiert OBJ in GLB. Abhängigkeiten müssen im Modellordner liegen.
- **TXT / PDF** Legen Sie eine einzelne Datei zur Prüfung und Bearbeitung in Aus Text erstellen ab. Erst Anwenden erstellt Objekte. Gescannte PDFs benötigen eine Textebene.
- **GDTF** öffnet **Scheinwerfer hinzufügen** mit aktiviertem fortlaufendem Platzieren. Bestätigen Sie die Einstellungen und klicken Sie in der empfangenden Ansicht, um jeden Scheinwerfer zu platzieren. Escape oder ein Rechtsklick beendet den Vorgang und entfernt die verbleibende Vorschau. Deaktivieren Sie die fortlaufende Platzierung für eine feste Anzahl. Das Projekt behält eine Kopie der Definition.
- **MVR** bietet das Öffnen als neues Projekt oder das Zusammenführen mit dem aktuellen Projekt an. Importierte Objekte behalten ihre Koordinaten.
- **PSTG** öffnet das Projekt und fragt bei Änderungen nach dem Speichern.

Legen Sie eine einzelne Projektdatei oder mehrere GDTF-Dateien ab. Nach jeder GDTF-Datei können Sie mit der nächsten fortfahren oder die übrigen überspringen. Bereits platzierte Scheinwerfer bleiben erhalten. Beenden Sie eine laufende Platzierung, bevor Sie weitere Dateien ablegen.
Die Eigenschaften zeigen Bemaßungsgeometrie und gemessene Abstände auf den nächsten Millimeter gerundet. Dezimalfuß sind Näherungswerte. Ändern Sie bei einer einzelnen bearbeitbaren Videoleinwand unter Geometrie Breite, Höhe oder Tiefe, ohne die Leinwand zu verschieben.

## Konflikte bei der Zusammenführung

Bei UUID-Konflikten können Sie neue UUIDs für eingehende Objekte erzeugen (Standard; beide Szenen bleiben erhalten), passende Projektobjekte ersetzen oder kollidierende eingehende Objekte überspringen.

Verweist ein Scheinwerfertypname auf eine andere GDTF-Definition oder einen anderen Modus, verwenden Sie die aktuelle Projektdefinition, behalten Sie die importierte Definition unter einem neuen Typnamen oder brechen Sie ab. Eine abgebrochene oder fehlgeschlagene Zusammenführung stellt das aktuelle Projekt wieder her.

Doppelte DMX-Adressen erzeugen nicht blockierende Warnungen in der Console. Prüfen und korrigieren Sie den Patch nach der Zusammenführung.

## Ressourcen und Projektspeicherung

Importierte GDTFs, Symbole und Modelle bleiben in den Projektressourcen erhalten und können nach Speichern und erneutem Öffnen wieder aufgelöst werden. Prüfen Sie fehlende Profile und Modi vor dem Export; siehe [GDTF-Download](gdtf-download.md) und [Fehlerbehebung](troubleshooting.md).

Speichern Sie laufende Arbeiten als `.pstg`. Das erhält Perastage-Projektkontext, Layouts und Projektsymbole. MVR ist das Austauschformat. Perastage speichert eigene Austauschmetadaten in standardkonformen, anwendungseigenen UserData; andere Anwendungen behalten diese möglicherweise nicht.

Importierte Werte von FixtureID, FixtureIDNumeric und UnitNumber bleiben bei unterstützten Fixtures, Traversen, Supports und Szenenobjekten erhalten, einschließlich Nullwerten, Duplikaten und dem optionalen Vorhandensein von UnitNumber. Kopieren und Zusammenführen nummerieren diese Kennungen nicht automatisch neu. Werte außerhalb des unterstützten Ganzzahlbereichs blockieren Speichern und Export; bewahren Sie die Quelldatei auf. Die Nummerierung kann weiterhin ausdrücklich geändert werden.

## MVR exportieren

1. Wählen Sie **File → Export MVR...**.
2. Wählen Sie ein Ziel; wenn verfügbar, verwendet der vorgeschlagene Dateiname den Projektnamen.
3. Exportieren Sie und prüfen Sie das Ergebnis in der empfangenden Anwendung.

Die [Einstellungen](preferences.md#mvr-import---export) bieten eine Kompatibilitätsoption für Traversengeometrie. In PSTG gespeicherte Projektsymbole werden weder nach MVR exportiert noch in GDTFs eingebettet.

Der normale Export verwendet immer kanonisches MVR und entspricht bei gleichem Szenenzustand der `scene.mvr` im PSTG. Für eine alternative Datei aktivieren Sie **Kompatibilitätsexport für diese Datei verwenden** im Exportdialog und wählen die Darstellung. Die gespeicherte Voreinstellung schlägt diese Auswahl vor; sie aktiviert den Kompatibilitätsexport nicht automatisch. Direktes Geometry3D löst die Symbol/Symdef-Verweise der Traversen auf, ohne die Projektszene oder ihre Kennungen zu verändern.


## Projektwiederherstellung

Wenn das normale Speichern fehlschlägt, versucht Perastage, den aktuellen
Arbeitsstand in einer separaten Datei `.recovery.pstg` zu sichern, und zeigt
den vollständigen Pfad an. Die bisherige Projektdatei bleibt unverändert.
Die Bearbeitungssitzung gilt weiterhin als ungespeichert. Öffnen Sie die
angezeigte Datei über **Datei → Öffnen** und wählen Sie **Speichern unter**,
um nach Behebung des Problems ein normales Projekt anzulegen. Suchen Sie
fehlende Originalressourcen und stellen Sie deren Verknüpfungen wieder her.

Wenn beim Speichern Szenenreparaturen gemeldet werden, öffnen Sie das
gespeicherte Projekt erneut, um mit der reparierten Szene weiterzuarbeiten.
Das Diagnoseprotokoll führt die Reparaturen auf.

Nach dem Import können Sie mit geöffneter Übersicht weiterarbeiten. **Details** zeigt die einzelnen Meldungen der Gruppen. Schwere Fehler stoppen den Import und erhalten die vorige Szene.
