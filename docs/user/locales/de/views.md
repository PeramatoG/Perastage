# Ansichten

Prüfen Sie mit 3D räumliche Beziehungen und Ausrichtungen, mit 2D Pläne, Positionen und Lesbarkeit. Ausgeblendete Ansichtsbereiche öffnen Sie über **View**.

## Szenennavigator

Öffnen Sie **Ansicht → Szenennavigator**, um das andockbare Fenster zu sehen.
**Ebenen** behält die Sichtbarkeit und die aktive Ebene bei. **Klassen**,
**Gruppen** und **Positionen** bieten jeweils eine Suche und ein Menü **Aktionen**.
Die Suche filtert nur die Zeilen im Fenster und zeigt bei Gruppentreffern die
übergeordneten Elemente weiter an.

Jeder Reiter hat Symbole zum Hinzufügen, Umbenennen, Löschen und Öffnen von **Aktionen**. In Gruppen hebt das Löschsymbol die Gruppierung auf und behält die Objekte. Unter **Mitglieder anzeigen...** stehen Namen, Typen und UUIDs. Die Übersicht enthält auch Mitglieder verschachtelter Gruppen.

Mit **Szenenauswahl zuweisen** weisen Sie eine MVR-Klasse oder Hängeposition zu.
**Ohne Klasse** oder **Nicht zugewiesen** hebt die jeweilige Zuordnung auf.
**Mitglieder auswählen** ersetzt die Szenenauswahl durch bearbeitbare Mitglieder.
Prüfen Sie bei gleichen Namen die UUID der Definition. Weisen Sie Mitglieder
vor dem Löschen neu zu oder heben Sie deren Zuordnung auf. Erhaltene
MVR-Referenzen können das Löschen verhindern. In den Datenansichten zeigt die
Vorgabe **Organisation** die Spalten **Klasse** und **Übergeordnete Gruppe**. Doppelklicken Sie
auf **Klasse** oder **Hängeposition**, um per UUID zuzuweisen. **Übergeordnete Gruppe** zeigt
die direkte übergeordnete Gruppe.

Das Gruppenmenü unterscheidet die Auswahl der Gruppe, direkter Kinder und
untergeordneter Objekte. **Gruppierung aufheben** verschiebt den Inhalt unter
die übergeordnete Gruppe und behält die Weltkoordinaten bei.
**Szenenauswahl aus Gruppen entfernen** verschiebt die gewählten Objekte
auf die Ebene zurück und behält ihre Weltkoordinaten. Alle Objekte behalten
ihre Ebene.

Rigging berechnet Summen getrennt pro Positions-UUID. Mehrdeutige Altdaten
machen die betroffenen Summen unverfügbar. Automatische und manuelle Lasten
bleiben erhalten. Mit **Zusatzgewicht zuordnen…** weisen Sie ein älteres
Zusatzgewicht einer Position zu.

Unter Ebenen bleibt **Keine Ebene** ganz oben. Im Aktionsmenü lassen sich **Alle Ebenen anzeigen** oder **Alle Ebenen ausblenden**, einschließlich Keine Ebene. Beide Aktionen lassen sich rückgängig machen.

**Gesamte Szene anzeigen** in einer beliebigen Navigator-Registerkarte setzt auch den Gerätetypfilter der Übersicht zurück. **Gesamte Szene ausblenden** blendet alle Ebenen aus.

Das Auge unter **Sichtbar** blendet eine Ebene ein oder aus. Das Schloss unter **Bearbeitbar** sperrt oder entsperrt die Ebene. Bei einer ausgeblendeten oder gesperrten Ebene ist der Name abgedunkelt. Beide Aktionen sind auch im Kontextmenü der Ebene verfügbar.

Ebenen, Klassen und Positionen bieten getrennte Steuerelemente für **Sichtbar** und **Bearbeitbar** bei vorhandenen Definitionen. Das Menü enthält auch Aktionen für alle Einträge des jeweiligen Reiters oder die gesamte Szene. Das Einblenden der gesamten Szene setzt den Gerätetypfilter der Übersicht zurück. Das Entsperren lässt die Sichtbarkeit unverändert. Die interaktiven Ansichtsfilter sind von den Layoutfiltern unabhängig.

Sichtbar und Bearbeitbar sind standardmäßig die ersten beiden Spalten in Ebenen, Klassen und Positionen. Das Augensymbol in der **Geräteübersicht** steuert die Sichtbarkeit nach Gerätetyp. Sichtbare gesperrte Objekte bleiben auswählbar. Ihre Verschiebegriffe sind ausgeblendet und die Koordinaten im Positionswerkzeug sind schreibgeschützt.

Unter Gruppen ändern Auge und Schloss neben den Details die Einstellungen der ausgewählten Gruppe. Geerbte Einschränkungen stehen in den Details. Zeilen wie **Ohne Klasse** und **Nicht zugewiesen** haben leere Zugriffszellen.

## Navigieren und prüfen

Ziehen Sie in 3D zum Orbitieren, mit Umschalt oder mittlerer Maustaste zum Verschieben und nutzen Sie das Mausrad zum Zoomen. Rechtsklick und **Render style** ändern die Darstellung, einschließlich Farben nach Typ, Ebene oder Universum.

Ziehen Sie in 2D auf freier Fläche zum Verschieben und nutzen Sie das Mausrad zum Zoomen. Wählen Sie Szenenelemente, um ihre Zeilen in Fixtures, Trusses, Supports und Objects abzugleichen. Doppelklicken Sie eine Zelle innerhalb einer Mehrfachauswahl, um diese Spalte für die ausgewählten Zeilen zu bearbeiten.

## Positionswerkzeug

Öffnen Sie **View → Position Tool** im 2D- oder 3D-Arbeitsbereich. Dasselbe Fenster lässt sich andocken, lösen, skalieren oder ausblenden; Position und Sichtbarkeit werden mit dem Arbeitsbereich gespeichert. Ohne Auswahl sind die Koordinatenfelder deaktiviert.

X, Y und Z teilen sich eine flexible Zeile in einem kompakten Fenster.

Das Fenster erscheint in 2D und 3D standardmäßig unter Summary in der rechten Spalte. Die Pfeile jeder Achse verschieben jedes effektive Ziel pro Klick um 1 mm in metrischen Einheiten oder 0,01 Fuß in imperialen Einheiten. Unterschiedliche Werte und gespeicherte Präzision bleiben erhalten. Jeder Klick lässt sich rückgängig machen.

X, Y und Z sind absolute Weltkoordinaten des Einfügepunkts. Bearbeiten Sie ein Feld und drücken Sie die Eingabetaste oder verlassen Sie das Feld, um den Wert anzuwenden. Die anderen Achsen, Drehung und Skalierung bleiben erhalten. Escape verwirft die noch nicht bestätigte Eingabe. Jede bestätigte Änderung bildet einen Rückgängig-Schritt. Leere oder ungültige Eingaben verschieben nichts.

Bei Mehrfachauswahl werden gemeinsame Koordinaten angezeigt; unterschiedliche Koordinaten bleiben leer. Ein eingegebener Wert setzt diese absolute Koordinate für jedes effektive Ziel einzeln. Gruppierte Kinder folgen den Einstellungen unter **Selection & Movement**.

Kleine rote Quadrate markieren die effektiven Einfügepunkte in den Ansichten Oben, Unten, Vorne und Seite des interaktiven 2D-Viewers. Ihre Bildschirmgröße bleibt konstant. Sie erscheinen nicht in Aufnahmen, gedruckten Layouts oder Exporten. In 3D werden keine Markierungen angezeigt.

Die Einheiten folgen **Preferences → Units**: Meter mit drei Nachkommastellen oder das vorhandene imperiale Fußformat. Einheitensuffixe und Eingaben in Fuß/Zoll werden unterstützt. Die Anzeige rundet keine gespeicherten Positionen.

## Verschieben und auswählen

- **Drag Move** aktiviert das Ziehen von Szenenauswahlen mit der linken Maustaste; standardmäßig deaktiviert.
- **Axis Lock** beschränkt Bewegungen. Ohne Sperre bewegen Sie frei in 2D oder auf einer zur Kamera ausgerichteten Ebene in 3D.
- **Local Axes** ändert die Transformationsachsen der Ansicht.
- **Magnet** rastet beim Verschieben oder Einfügen an kompatiblen Ankern ein.
- In 3D berücksichtigen Hervorhebung und Mausklick standardmäßig nur die Kategorie der aktiven Tabelle. In der Gerätetabelle blockiert eine kreuzende Traverse die Geräteauswahl daher nicht.
- **Cross-table Actions** erlaubt Ansichtsaktionen für Objekttypen außerhalb der aktiven Tabelle; standardmäßig deaktiviert.

Gruppenbewegungen folgen den [Einstellungen für Auswahl und Bewegung](preferences.md#auswahl-und-bewegung). Prüfen Sie die Endposition in beiden Ansichten und verwenden Sie bei Bedarf Undo.

Tastatur-, Maus- und Console-Eingaben beschreibt [Tastenkürzel und Befehlsleiste](shortcuts-and-command-bar.md). Druckseiten erstellen Sie mit [Layouts und PDF](layouts.md).

## Szenenobjekte ausrichten

Verwenden Sie die gemeinsame Symbolleiste **Ausrichtung** im 2D- oder 3D-Arbeitsbereich. Wählen Sie mindestens zwei effektive Ziele in Ansichten oder Tabellen aus. Wählen Sie **Gesamtausdehnung**, **Zuerst ausgewählt** oder **Zuletzt ausgewählt** und danach **Oben ausrichten**, **Unten ausrichten**, **Links ausrichten**, **Rechts ausrichten**, **Horizontal zentrieren** oder **Vertikal zentrieren**. Die erste/letzte Referenz folgt der Auswahlreihenfolge über Objekttypen hinweg und bleibt fest. Entfernen und erneutes Auswählen macht ein Objekt zum neuesten. Neue Sammelauswahlen verwenden eine stabile UUID-Reihenfolge; Tabellensortierung erhält die bisherige Reihenfolge.

In 2D zeigen X, Y und Z die Ansichtsebene an (XY oben, XZ vorne, YZ seitlich). In 3D wählst du eine Achse für eine Gerade oder zwei für eine Ebene. Bei keiner oder drei Achsen kannst du mit ausgeschalteter Achsensperre frei in der Bildschirmebene ziehen. Der Magnet beachtet die Einschränkung. Drehe die Ansicht bei seitlicher Sicht auf die Ebene. Ausrichten erhält die dritte Koordinate, Drehung und Skalierung. Ohne Achsenpaar gilt die letzte Ausrichtungsebene, anfangs XY. Standardansichten können sie ändern. Beim Schwenken gilt die Tiefe unter dem Mauszeiger zu Beginn oder über leerem Raum die Tiefe des Kameraziels.

Eine geänderte Ausrichtung erzeugt einen Rückgängig-Schritt; Wiederholung ohne Änderung erzeugt keinen Verlauf. Im Modus für geometrische Grenzen bricht fehlende physische Geometrie den gesamten Vorgang ab; die Diagnose nennt UUID/Ressource. Dummy-Kettenzüge ohne physische Geometrie können nicht anhand ihrer Ausdehnung ausgerichtet werden. Layout-Ausrichtung ist nicht enthalten.

Wählen Sie **An geometrischen Grenzen ausrichten** (Standard) für physische Kanten und Mittelpunkte oder **An Einfügepunkten ausrichten** für Weltursprünge. Diese beiden Symbole schließen sich gegenseitig aus und gelten für alle Referenzen und Ebenen. Bei Erster/Letzter als Referenz und Einfügepunkten richten Links/Rechts/Horizontal zentrieren dieselbe horizontale Koordinate aus; Oben/Unten/Vertikal zentrieren die vertikale. Ausdehnung verwendet das Minimum/Maximum der Punkte oder deren Mitte zum Zentrieren. Gruppen verwenden ihren eigenen Weltursprung und verschieben ihre Nachkommen gemeinsam. Dieser Modus benötigt keine Geometrie und wird ausdrücklich gewählt; fehlende geometrische Grenzen werden niemals automatisch ersetzt.

## Gespeicherte Bemaßungen

Das **Bemaßungswerkzeug** befindet sich neben den Messwerkzeugen. Die Hauptschaltfläche verwendet den zuletzt gewählten Typ. Der Pfeil und **Werkzeuge → Bemaßungen** bieten horizontale, vertikale und ausgerichtete Bemaßungen, die Verwaltung der Tabelle und die Umwandlung einer bestätigten Messung. Klicke zwei Punkte an, lege den Linienabstand fest und bestätige. Halte Strg für den Objektmittelpunkt gedrückt. Esc bricht ab.

In der Bemaßungstabelle sind auch ausgeblendete Einträge verfügbar. Bei aktiver Tabelle oder tabellenübergreifenden Aktionen sind Bemaßungen in 2D und 3D auswählbar. Ziehe die Griffe in 2D oder bearbeite die Koordinaten in den Objekteigenschaften. Ein neuer Abstand verschiebt nur den zweiten Punkt in der Messebene.

Neue Bemaßungen entstehen auf der aktiven Ebene. Weise sie in der Tabelle oder den Eigenschaften einer Ebene zu. Gesperrte Ebenen schützen vor Bearbeitung. Die Anzeige lässt sich getrennt für 2D, 3D und jeden Layout-Ansichtsbereich einstellen. Sichtbare Bemaßungen erscheinen im Vektor-PDF. PSTG speichert sie im Projekt. Beim MVR-Austausch werden sie ausgelassen.

## Dynamische Gerätebeschriftungen

Wählen Sie im Editor Projekt oder Auswahl und die Ansicht von oben, vorne, der Seite oder unten. Aktivieren Sie das Feld und wählen Sie die Zeile für Schrift, Kontur und Position aus. Ziehen Sie den Text in der Vorschau. Neue Felder sind zunächst ausgeblendet. Fehlende Werte bleiben leer.

Verfügbar sind Name, numerische ID, ursprüngliche MVR-ID, Gerätenummer, Typ, Hersteller, Kategorie, Adresse, Modus und Belegung des ersten DMX-Blocks, Ebene, Klasse, direkte Gruppe, Position, Fokuspunkt, Funktion, Farbfilter, Gewicht und Leistungsaufnahme. Bearbeiten Sie die Funktion in den Eigenschaften oder der optionalen Gerätespalte. Der Farbfilter zeigt die MVR-Farbe als Hexwert unabhängig von der Planfarbe an und bestimmt keine Filterfolie.

Im Layout gilt zuerst das Projekt, dann das Profil, danach die Ansicht und zuletzt das Gerät in der Ansicht. Neue Felder erfordern Version 5 des Präsentationsformats.

Klicken Sie in 2D, 3D oder der Tabelle mit der rechten Maustaste auf ein Gerät, um Beschriftungen zu bearbeiten. Die Eingabetaste übernimmt Zahlen, ohne den Editor zu schließen. Positive Winkel drehen jedes Feld gegen den Uhrzeigersinn um seinen Anker. Der automatische Zoom erfasst alle Texte. Mausrad und Ziehen mit der mittleren Taste deaktivieren ihn, ohne Positionen zu ändern. Verwenden Sie **Ansicht einpassen** einmalig oder aktivieren Sie **Automatischer Zoom** erneut.

## Platzieren und bearbeiten

Doppelklicke unter **Ebenen** in die Spalte für die aktive Ebene. Der grüne Haken zeigt das Ziel neuer Objekte und Bemaßungen. Die Zeilenauswahl ändert es nicht. Wähle mit Strg/Cmd oder Umschalt mehrere Ebenen. Das Löschen entfernt auch den Inhalt und lässt sich in einem Schritt rückgängig machen.

Gib beim Platzieren absolute Koordinaten in den aktuellen Einheiten ein, etwa `-6,5; 3; 12`. Eingabe übernimmt die Werte ohne Einrasten. Esc leert das Feld oder bricht bei leerem Feld ab. Doppelklicke auf einen Scheinwerfer, um Name, Ebene, ID und Adresse zu ändern. Aktiviere eine Tabellenzelle für die ausgewählten Zeilen. Ein geschütztes Objekt verhindert die gemeinsame Änderung.

Unter **Fokuspunkte** kannst du bei aktivierter Ziehfunktion eine entsperrte Markierung verschieben. Weise den Punkt unter **Objekteigenschaften → Organisation** zu. Unter **Video** lassen sich Breite, Höhe und Tiefe parametrischer Bildschirme in den Eigenschaften ändern. Quellen werden ohne Wiedergabe gespeichert. Manche importierten Geräte sind schreibgeschützt.
