# Preferenze

Apri **Edit → Preferences**. Passando da una categoria all’altra, le modifiche rimangono in sospeso. **Apply** salva senza chiudere, **OK** salva e chiude e **Cancel** scarta le modifiche successive all’ultima applicazione.

## Generale

- **Language:** scegliere la lingua dell’interfaccia; riavviare Perastage per applicarlo.
- **Units:** scegliere unità di distanza e peso. Le modifiche dell'unità si applicano immediatamente.
- **Updates:** con **Check on startup (recommended)** Perastage controlla gli aggiornamenti al massimo una volta ogni 24 ore. Puoi disattivare i promemoria per una versione specifica. **Manual only** disattiva il controllo all’avvio. Per eseguire un controllo manuale, scegli **Help → Check for Updates**.

Le installazioni dirette segnalano solo le versioni stabili di GitHub che cambiano il primo o il secondo numero di versione. Microsoft Store gestisce gli aggiornamenti della propria edizione. **Aiuto → Controlla aggiornamenti** apre lo Store o propone la pagina ufficiale se l’app non si apre.

Scegli italiano o portoghese brasiliano in **Lingua** e riavvia Perastage per cambiare la lingua dell’interfaccia e della guida offline.

### Cache

Scegli una dimensione, un valore personalizzato in MiB o Illimitata. Il limite iniziale è 5 GB. LRU elimina prima le voci inutilizzate da più tempo, FIFO quelle create per prime. Entrambi puntano a circa il 90% di occupazione. Interrompi memorizzazione nella cache conserva le voci e ignora le scritture che supererebbero il limite. Applica attiva anche i limiti ridotti. Gli avvisi nel registro sono facoltativi.

**General → Cache** mostra la posizione della cache di sola lettura e l'utilizzo del disco corrente. **Open Cache Folder** apre la cartella nel file manager di sistema. **Clear Cache...** chiede conferma ed elimina immediatamente le cache Regenerable Perastage, indipendentemente da Apply, OK o Annulla. La geometria viene ricostruita secondo necessità; il catalogo GDTF si scarica di nuovo quando è online. Configurazione, registri, credenziali, librerie, file GDTF, dizionari e progetti sono conservati. Se alcuni file non possono essere eliminati, Perastage segnala il guasto e aggiorna la dimensione mostrata. Le cache persistenti vivono sotto la directory dei dati dell'applicazione per utente in `cache/`, piuttosto che accanto alle risorse di origine.

## Importazione

**Rider Import** controlli **Auto patch after import**, livelli automatici per tipo di posizione o di apparecchio, e altezze, posizioni e margini LX predefiniti. I campi di distanza seguono le impostazioni dell'unità. Vedi [Crea da testo](create-from-text.md).

## Spettatore

### Visualizzatore 3D

Scegli la presentazione di rendering e **Performance → Model detail**:

- **Standard** (predefinito) visualizza prima la geometria disponibile e prepara dettagli ridotti mentre è inattivo.
- **Low** semplifica i modelli pesanti in modo più aggressivo e utilizza sempre proxy di navigazione.
- **High** mostra tutti i dettagli disponibili creati.

**Use a simplified proxy while navigating** è abilitato per impostazione predefinita in Standard e automatico in Low. High conserva il dettaglio completamente statico; è possibile disabilitare il suo proxy di navigazione per l'ispezione completa dei dettagli. I proxy disponibili semplificano temporaneamente gli apparecchi non selezionati durante la navigazione veloce, quindi ripristinano il dettaglio scelto. Grandi scene si riempiono progressivamente in modo da poter iniziare a navigare prima che ogni modello sia pronto. Applicare le modifiche al prossimo ridisegnamento senza riaprire il progetto. La geometria di origine, le risorse GDTF, i simboli 2D e la geometria esportata rimangono invariate.

Durante il caricamento, la barra di stato di fondo sinistra mostra le richieste di risorse completate, il totale e una percentuale. La nuova geometria appare automaticamente, senza spostare la fotocamera. Il caricamento delle pause durante la navigazione e riprende dalla stessa posizione in seguito. Un messaggio di preparazione separato copre i proxy di navigazione; **Ready** appare dopo l'aggiornamento finale della scena. Se una risorsa non è disponibile, la barra di stato punta alla Console quando si carica le finiture.

La chiusura dell'applicazione mette in pausa il lavoro di viewport prima di chiedere se salvare. **Cancel** riprende in attesa di carico; confermando la chiusura scarta la preparazione di runtime rimanente.

### Selezione e movimento

**Invert vertical panning in 2D Viewer** inverte lo spostamento verticale della vista con il mouse nelle viste ortografiche indipendenti. L’opzione è disattivata per impostazione predefinita. Il trascinamento degli oggetti e lo zoom mantengono le direzioni abituali.

Scegliere quali tipi di oggetti spostare il loro gruppo di root contenente durante le trasformazioni di mouse, Console e Magnet. Le tralicci raggruppate spostano il loro gruppo per impostazione predefinita; gli apparecchi, i supporti e gli oggetti della scena si muovono in modo indipendente. La selezione diretta del gruppo sposta il gruppo. Le modifiche della tabella riguardano solo l'oggetto modificato.

**Show anchor references while moving or inserting elements** visualizza gli ancoraggi magnetici compatibili durante il movimento o l'inserimento. Queste guide non sono il contenuto di scena o di esportazione. Cambiare le preferenze di movimento non cambia la gerarchia del progetto o contrassegnarlo come modificato.

### Punti di messa a fuoco

**Automatic focusing** inadempienze a **Conventional fixtures only**. Questa modalità mira a apparecchi che hanno Pan o Tilt virtuale adatti ed esclude qualsiasi apparecchio con DMX Pan o Tilt fisico. **All compatible fixtures** valuta anche l’articolazione fisica. **Disabled** ripristina la visione scritta mantenendo le assegnazioni di Focus Point.

**Rotate complete fixture model when suitable articulation is unavailable** è spento per impostazione predefinita. Richiede una direzione affidabile Beam e può ruotare i componenti di montaggio. Non può estendere i limiti di movimento fisico di un apparecchio.

**Focus lines** può essere nascosto, mostrato per apparecchi e punti selezionati, o mostrato per tutti i collegamenti visibili. Ambra segna un collegamento in cui la trave non è nota per raggiungere il bersaglio. Le linee sono guide di viewport. I simboli tecnici mantengono il loro orientamento all'installazione. Proprietà dell'oggetto mostra lo stato e gli angoli di mira sotto **Focus orientation**.

MVR e PSTG mantengono le matrici di installazione originali, i riferimenti GDTF e Focus. Perastage calcola la posa quando si visualizza la scena. Altre applicazioni possono interpretare lo stesso Focus Point in modo diverso.

## Interfaccia

### Tavoli

Apri **Preferences → Interface → Tables** e scegliere Apparecchi, Tralicci, Supporti, Oggetti o Livelli. Spuntare le colonne per mostrare, utilizzare **Up** e **Down** per cambiare il loro ordine, e inserire una larghezza in pixel logici. L'anteprima mostra le intestazioni visibili. Mantenere almeno una colonna visibile. Gli livelli mostrano sempre il loro nome.

Utilizzare il selettore sopra la tabella per cambiare immediatamente i preset. L'ingranaggio apre lo stesso editor e fornisce **Save as Preset**, **Manage Presets** e **Reset to Defaults**. **Default** ripristina la presentazione originale. **All** mostra ogni colonna. **Essential** e gli altri preset di fabbrica offrono layout più brevi per attività specifiche.

Conserva fino a cinque preset nominati per tabella. Modifica in un preset salvato produrre un **Custom** layout di lavoro. Uso **Update preset** per sostituire l'istantanea salvata, oppure **Save As** per conservare una copia separata. La commutazione dei preset sostituisce il layout di lavoro. Reimpostare ripristina Default e mantiene salvati i preset. La presentazione della tabella segue le preferenze dell'utente tra i progetti. Le selezioni di stampa e CSV rimangono indipendenti, anche per le colonne nascoste.

### Stampa delle tabelle ed esportazione CSV

In **File → Stampa tabella** o **Esporta CSV** la tabella attiva è preselezionata. Per una sola tabella puoi scegliere e ordinare le colonne. Per più tabelle vengono incluse tutte le righe, anche quelle degli oggetti nascosti nella vista, e tutte le colonne esportabili. **Seleziona tutto** include le sette tabelle. Ogni tabella inizia su una nuova pagina di stampa. Per più CSV scegli una cartella e controlla i file da sostituire. Ogni tabella genera un file UTF-8 con valori separati da virgole.

## Formati

### Risorse GDTF

Le preferenze GDTF gestiscono le credenziali di condivisione. Perastage memorizza automaticamente i simboli Top/Front/Side/Bottom in PSTG. Salvare il progetto per conservare i simboli generati e gli override degli utenti; non diventano risorse GDTF o MVR. L’editor degli apparecchi ispeziona gli SVG creati per modello e conserva i loro byte e offset. Le modifiche esplicite di proprietà fisica rimangono disponibili.

### Importazione ed esportazione MVR

**Automatically close the GDTF download window when finished** è disattivato per impostazione predefinita, anche per le installazioni esistenti. Dopo il download, la coda mantiene visibili gli stati finali, i colori, il progresso e il riepilogo fino a quando non si fa clic **OK** o chiudere la finestra. L'importazione continua poi. Abilitare questa opzione per continuare automaticamente quando la coda termina. Durante i download, **Cancel** o il pulsante di chiusura della finestra richiede la cancellazione; i download completati vengono conservati e gli apparecchi rimanenti utilizzano i fallback esistenti. Questa preferenza viene salvata tra i riavvii ed è indipendente dalle credenziali di GDTF Share.

**Truss geometry export mode** offerte:

- **Standard MVR representation** (default): conservare i riferimenti dei simboli importati, ove possibile.
- **Direct Geometry3D for truss symbols:** espandere i riferimenti dei simboli di traliccio per la ricezione di applicazioni che necessitano di geometria diretta.

Entrambi scrivono l'uscita compatibile con MVR 1.6. I salvataggi del progetto mantengono la rappresentazione standard. Le scelte di importazione sono descritte in [Aprire file MVR](opening-mvr-files.md).

L'esportazione normale utilizza sempre l'MVR canonico, corrispondente `scene.mvr` salvati in PSTG per lo stesso stato di scena. Per creare un file alternativo, abilitare **Use compatibility export for this file** nella finestra di dialogo di esportazione e scegliere la rappresentazione. La preferenza salvata suggerisce questa scelta; non abilita automaticamente l'esportazione di compatibilità. Direct Geometry3D espande i riferimenti Symbol/Symdef senza modificare la scena del progetto o i suoi identificatori.
