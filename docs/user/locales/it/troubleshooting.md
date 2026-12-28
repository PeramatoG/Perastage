# Risoluzione dei problemi

## Problemi di apertura e importazione MVR

Confermare l'estensione è `.mvr`, provare un altro file per isolare il problema e rivedere i messaggi di importazione nella Console. Usa il [Ispettore](inspector.md) di esaminare un pacchetto esterno senza importarlo. Per unire i conflitti, vedi [Aprire file MVR](opening-mvr-files.md).

## Apparecchi GDTF mancanti o non corretti

Controllare la definizione dell'apparecchio e la modalità DMX selezionata. Uso **Tools → Download GDTF** per i profili e **Tools → Edit dictionaries** per le mappature locali. Riaprire e rivedere la scena dopo aver corretto i profili mancanti. Rivedere il modello selezionato nell'Editor di correnti; i simboli del progetto sono memorizzati in modo indipendente in PSTG.

## Libreria utente

Usa **Tools → Open user library folder**; su Windows l'impostazione predefinita è `%LOCALAPPDATA%\Perastage\library\`. Conferma che il tuo profilo utente è scrivibile e esegui il backup dei contenuti personalizzati prima di sostituire i file. Modificare i file della libreria utente piuttosto che i valori predefiniti installati.

## Problemi di layout e PDF

Selezionare un layout non vuoto, controllarne i fotogrammi e l'orientamento e verificare il contenuto della scena/tabella prima **File → Print Layout...**. Scegli una destinazione scrivibile e un nome di file non vuoto. Rivedere il PDF esportato; vedi [Layout e PDF](layouts.md) per il flusso di lavoro.

## Errori durante il salvataggio del progetto

Salvare e salvare Come chiudere l'indicatore di salvataggio e ri-abilitare Perastage prima di mostrare una finestra di dialogo di guasto. L'indicatore appartiene alla finestra di Perastage e non ha stile sempre in alto a livello di sistema.

Duplicare importato SceneObject UUIDs e vuoti campi Truss GDTF opzionali non impediscono più il normale risparmio di progetto o l'esportazione di MVR canonico. Gli oggetti separati, le assegnazioni di classe e le risorse del modello condiviso vengono mantenuti. Le rilegature complete opzionali Truss/Support vengono omesse con avvisi precisi nel registro; il risultato dell'esportazione MVR espone anche i dettagli di avviso.

I nodi video/proiettori standard, i simboli annidati e i bambini parametrici vengono mantenuti durante il normale risparmio di progetto e l'esportazione di MVR; non hanno bisogno di un editor per sopravvivere. I difetti di origine recuperabili vengono riparati o proiettati con avvisi specifici sul campo nel registro. I riferimenti multimediali / modelli mancanti e le relazioni non valide possono essere omessi mentre altri contenuti del progetto rimangono disponibili; i profili di apparecchio richiesti mancanti possono utilizzare la definizione generica installata. Le rivelazioni di recupero rimangono nella scena salvata e sono registrate su riaprire. Conservare il pacchetto sorgente originale per ripristinare le risorse mancanti. Per un errore effettivo dell'archivio, controllare la destinazione, le autorizzazioni e lo spazio libero. Le scritture non riuscite conservano il file precedente e lo stato di sessione non salvato. L'MVR importato non viene mai riscritto.

## Problemi di progetto e di runtime

Salvare una copia di progetto separata quando possibile, riavviare Perastage e riaprirlo. Ricontrollare i dati critici in 2D, 3D e tabelle. Per una navigazione 3D lenta, inferiore [Dettaglio del modello](preferences.md#visualizzatore-3d) o abilitare il proxy di navigazione. Confronta con un piccolo progetto per isolare i problemi specifici della scena.

## Credenziali di GDTF Share

I carichi e i download online richiedono un accesso all'account e alla rete; [navigazione del catalogo memorizzata nella cache](gdtf-download.md#navigazione-cache-e-offline) rimane disponibile offline.

Se Perastage avverte che il negozio di credenziali sicure runtime non è disponibile, la password è utilizzabile per l'operazione corrente ma non viene mantenuta. Verifica che il tuo negozio di credenziali del sistema operativo sia disponibile; Linux ha bisogno di un provider di servizi segreti attivo come GNOME Keyring o KWallet. Se l'avvertimento persiste in un pacchetto di rilascio, includerlo nel tuo rapporto. Non includere le password.

## Registri e rapporti diagnostici

Usa **Help → Open Logs Folder** per trovare `perastage.log`, il lancio precedente `perastage.previous.log`, e il `crash_reports` sottocartella.

Luoghi di registro predefiniti:

- Windows: `%LOCALAPPDATA%\Perastage\logs\`
- macOS: `~/Library/Logs/Perastage/`
- Linux: `${XDG_STATE_HOME}/perastage/logs/`, oppure `~/.local/state/perastage/logs/` Se non impostato.

Usa **Help → Export Diagnostic Report...** per un rapporto di testo con dettagli build/platform, disponibili informazioni OpenGL e righe di registro recenti. I rapporti rimangono locali e non vengono caricati automaticamente. Esamina il report prima di condividerlo, insieme ai passaggi di riproduzione e a un piccolo file di esempio quando possibile.

I guasti della catena di costruzione della sorgente, della dipendenza e della catena degli strumenti appartengono al [guida alla costruzione degli sviluppatori](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/build.md).
