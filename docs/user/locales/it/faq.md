# FAQ

## Perastage è un visualizzatore DMX in tempo reale?

- No. Si concentra sull'editing delle scene, sulla revisione MVR e sulla documentazione tecnica. Vedere il [Panoramica delle funzionalità](features.md).

## Qual è la differenza tra PSTG e MVR?

PSTG conserva il contesto del progetto Perastage, i layout e i simboli del progetto per la modifica continua. MVR scambia i dati della scena con altre applicazioni. Vedi [Aprire file MVR](opening-mvr-files.md).

## Quali piattaforme desktop sono supportate?

Windows, macOS e Linux. Vedi [Installazione](installation.md) e i pacchetti disponibili per il tuo rilascio.

## Perastage può importare ed esportare MVR?

Sì, compresa l'apertura di un nuovo progetto o la fusione nel progetto corrente. Vedi [Aprire file MVR](opening-mvr-files.md).

## Che cosa è l'ispettore MVR / GDTF? È solo lettura?

Naviga in snapshot di progetto o pacchetti esterni, definizioni, risorse e diagnostica senza modificare il progetto o il file. Vedi [Ispettore](inspector.md).

## Perastage può scaricare GDTF?

Sì, attraverso **Tools → Download GDTF**, con un account GDTF Share e accesso alla rete. Vedi [Download GDTF](gdtf-download.md).

## Posso sfogliare il catalogo GDTF memorizzato nella cache offline?

Sì, se esiste già una cache utilizzabile. Il download richiede ancora l'autenticazione online. Vedi [navigazione memorizzata nella cache](gdtf-download.md#navigazione-cache-e-offline).

## Sono supportati layout e PDF?

Sì. Sì. Comporre pagine stampabili ed esportare il layout selezionato con **File → Print Layout...**. Vedi [Layout e PDF](layouts.md).

## Dove sono i tronchi? Come faccio a segnalare un problema utile?

Usa **Help → Open Logs Folder** e **Help → Export Diagnostic Report...**. Includere i passaggi di riproduzione e rivedere i file prima della condivisione. Vedi [Risoluzione dei problemi](troubleshooting.md#registri-e-rapporti-diagnostici).

## È disponibile l’automazione esterna?

L'integrazione di OSC e MCP sono integrazioni locali sperimentali che richiedono una configurazione separata. Vedi lo sviluppatore [documentazione di integrazione](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/index.md) e [Adattatore MCP](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/mcp_adapter.md). Per i comandi incorporati di tutti i giorni, vedere [Scorciatoie e barra dei comandi](shortcuts-and-command-bar.md).

La versione autonoma include MCP. Attiva l’accesso per questa sessione in Preferenze → Interfaccia → Controllo esterno e copia la configurazione. Prova `discover_capabilities` prima. I comandi live richiedono Perastage su `127.0.0.1:49155` per impostazione predefinita. Controlla la porta, il codice di uscita, la diagnostica JSON e lo stderr sul guasto. Dopo un timeout, controllare la scena prima di ripetere una modifica. L’alias Microsoft Store è sperimentale. Se non puoi copiare, verifica gli alias di esecuzione nelle impostazioni di Windows.

I comandi offline della CLI funzionano anche con l’accesso in tempo reale disattivato. Per MCP, autorizza un client affidabile per il progetto corrente. Inizia con la sola lettura e concedi separatamente i permessi di modifica e di accesso al catalogo.

## Come faccio a scambiare file MVR su una rete locale?

Su una rete di fiducia, aperto **File → MVR-xchange...** su entrambe le stazioni. Scegliere l'interfaccia collegata alla stessa rete e utilizzare lo stesso gruppo. Clicca **Start**, allora **Discover Now**. Pubblica su una stazione e richiedi il file pubblicizzato dall'altra. Preparare l'esportazione può mettere brevemente in pausa l'interfaccia. **Stop** o chiudere la finestra di dialogo annulla i trasferimenti in sospeso. Controllare il registro e firewall, riavviare e richiedere di nuovo, se necessario.
