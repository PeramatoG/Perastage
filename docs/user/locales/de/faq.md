# FAQ

## Ist Perastage ein Echtzeit-DMX-Visualizer?

Nein. Der Schwerpunkt liegt auf Szenenbearbeitung, MVR-Prüfung und technischer Dokumentation. Siehe [Funktionsübersicht](features.md).

## Was unterscheidet PSTG von MVR?

PSTG erhält Perastage-Projektkontext, Layouts und Projektsymbole für weitere Bearbeitung. MVR tauscht Szenendaten mit anderen Anwendungen aus. Siehe [MVR-Dateien öffnen](opening-mvr-files.md).

## Welche Desktopplattformen werden unterstützt?

Windows, macOS und Linux. Siehe [Installation](installation.md) und die Pakete Ihrer Version.

## Kann Perastage MVR importieren und exportieren?

Ja, einschließlich Öffnen als neues Projekt und Zusammenführen mit dem aktuellen Projekt. Siehe [MVR-Dateien öffnen](opening-mvr-files.md).

## Was ist der MVR / GDTF-Inspektor? Ist er schreibgeschützt?

Er durchsucht Projektstände oder externe Pakete, Definitionen, Ressourcen und Diagnosen, ohne Projekt oder Datei zu ändern. Siehe [Inspektor](inspector.md).

## Kann Perastage GDTFs herunterladen?

Ja, über **Tools → Download GDTF** mit GDTF-Share-Konto und Netzwerkzugang. Siehe [GDTF-Download](gdtf-download.md).

## Kann ich den GDTF-Cache offline durchsuchen?

Ja, wenn bereits ein nutzbarer Cache vorhanden ist. Downloads benötigen weiterhin Online-Authentifizierung. Siehe [Cache-Suche](gdtf-download.md#zwischengespeicherte-und-offline-suche).

## Werden Layouts und PDF unterstützt?

Ja. Erstellen Sie Druckseiten und exportieren Sie das gewählte Layout mit **File → Print Layout...**. Siehe [Layouts und PDF](layouts.md).

## Wo sind Protokolle? Wie melde ich ein Problem sinnvoll?

Nutzen Sie **Help → Open Logs Folder** und **Help → Export Diagnostic Report...**. Beschreiben Sie Reproduktionsschritte und prüfen Sie Dateien vor der Weitergabe. Siehe [Fehlerbehebung](troubleshooting.md#protokolle-und-diagnoseberichte).

## Gibt es externe Automatisierung?

OSC und MCP sind experimentelle lokale Integrationen mit separater Einrichtung. Siehe [Integrationsdokumentation](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/index.md) und [MCP-Adapter](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/mcp_adapter.md). Alltägliche integrierte Befehle beschreibt [Tastenkürzel und Befehlsleiste](shortcuts-and-command-bar.md).

Die eigenständige Version enthält MCP. Aktivieren Sie den Zugriff für diese Sitzung unter Einstellungen → Oberfläche → Externe Steuerung und kopieren Sie die Konfiguration. Testen Sie `discover_capabilities`. Live-Befehle benötigen Perastage standardmäßig unter `127.0.0.1:49155`. Prüfen Sie bei Fehlern Port, Exitcode, JSON-Diagnosen und stderr. Prüfen Sie nach einer Zeitüberschreitung die Szene, bevor Sie eine Änderung wiederholen. Der Microsoft Store-Alias ist experimentell. Prüfen Sie die App-Ausführungsaliase in den Windows-Einstellungen, falls Kopieren nicht möglich ist.

Offline-Befehle der CLI funktionieren auch bei deaktiviertem Live-Zugriff. Autorisieren Sie für MCP einen vertrauenswürdigen Client für das aktuelle Projekt. Beginnen Sie mit Lesezugriff und vergeben Sie Bearbeitungs- und Katalogrechte getrennt.

## Wie tausche ich MVR-Dateien im lokalen Netzwerk aus?

Öffnen Sie in einem vertrauenswürdigen Netzwerk auf beiden Stationen **File → MVR-xchange...**. Wählen Sie die passende Netzwerkschnittstelle und dieselbe Gruppe. Klicken Sie auf **Start** und **Discover Now**. Veröffentlichen Sie auf einer Station und fordern Sie die angebotene Datei auf der anderen an. Die Exportvorbereitung kann die Oberfläche kurz blockieren. **Stop** oder das Schließen des Dialogs bricht laufende Übertragungen ab. Prüfen Sie bei Bedarf Protokoll und Firewall, starten Sie den Dienst neu und wiederholen Sie die Anfrage.
