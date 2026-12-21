# Panoramica delle funzionalità

Perastage è uno strumento desktop open source per il lavoro di illuminazione e truccatura della scena e la documentazione tecnica.

## Flussi di lavoro del progetto MVR

[Aprire, unire ed esportare MVR](opening-mvr-files.md), rivedere i conflitti e salvare il lavoro in corso come progetti PSTG.

## GDTF e GDTF Share

Utilizzare definizioni di apparecchi e dizionari locali, [ricerca/scarica GDTF](gdtf-download.md), sfogliare i dati del catalogo memorizzati nella cache offline e rivedere le revisioni e le modalità DMX. L'editor di apparecchi ispeziona i modelli e conserva le risorse GDTF create.

## MVR / GDTF Inspector

[Ispezione](inspector.md) snapshot di progetto e pacchetti esterni senza modificarli. Sfoglia alberi di scena/pacchetto, definizioni degli apparecchi, XML, anteprime e numeri riportati.

## Visualizzazione 2D e 3D

[Rivedere i piani e le relazioni spaziali](views.md), scegliere gli stili di rendering e utilizzare i controlli di movimento, asse e scatto. Regolare il dettaglio del modello per scene più grandi.

## Editing della scena, tabelle, patch e raggruppamento

Modificare apparecchi, tralicci, supporti e oggetti; rivedere i metadati e la patch; organizzare livelli e gruppi. Utilizzare le modifiche della tabella, il posizionamento continuo, Undo/Redo e l'incorporato [Console](shortcuts-and-command-bar.md).

## Crea da testo

[Generare scene di partenza](create-from-text.md) da piloti di testo, TXT o PDF incollati, rivedere le corrispondenze di tipo fixture, scegliere le modalità o continuare con il ripiego generico.

## Layout e documentazione PDF

[Disporre pagine stampabili](layouts.md) con viste 2D, legende, tabelle degli eventi, testo e immagini. Condividere modelli ed esportare PDF di layout.

## Integrazione locale sperimentale

OSC e [MCP](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/mcp_adapter.md) offrire un'integrazione locale sperimentale per l'automazione configurata separatamente. I contratti tecnici appartengono alla [documentazione degli sviluppatori](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/index.md).

## Piattaforme e fonte

Perastage supporta Windows, macOS e Linux ed è concesso in licenza sotto GNU GPL versione 3 o successiva. Vedi [Installazione](installation.md) per i pacchetti di rilascio e la [repository](https://github.com/PeramatoG/Perastage) per informazioni di fonte e di contributo.

## Patch DMX manuale

La patch manuale di un apparecchio conserva un valido avvio dell'Universo/Canale (canale 1-512), anche quando la sua impronta primaria GDTF supera quell'universo. Una cella del Canale rosso spiega overflow, impronte irrisolte o sovrapposizioni sul hover. Ad esempio, 180 canali a 1.400 si estenderebbero su 1.400–1.512 e 2.1-2.67 nell'ambito di ipotetici percorsi automatici di Auto Span. Questo è informativo: l'MVR standard memorizza l'avvio, non garantisce il routing e l'applicazione di ricezione / controller deve supportarlo. Le pause secondarie DMX rimangono invariate. AutoPatch e patch sequenziali multi-fixture intenzionali mantengono il loro comportamento di involucro dell'universo esistente.

## Visualizzatore del patch DMX

Apri **View → DMX Patch** per ispezionare i 512 canali di qualsiasi universo sotto la finestra attiva 2D/3D. Le celle compatte e il conteggio delle colonne si adattano automaticamente alla larghezza disponibile; immettere un numero dell'universo per ispezionare un universo vuoto. I colori seguono i colori di presentazione del apparecchio, le etichette mostrano gli attributi del canale GDTF fisico e il testo del mouse identifica ogni occupante e rottura. Le cellule a strisce indicano sovrapposizioni. L'elenco diagnostico spiega le definizioni mancanti, le assegnazioni e il trabocco; i canali oltre i 512 non sono continuati in un altro universo. La griglia si apre in modalità di ispezione. Chiuderlo per recuperare lo spazio della finestra; la visibilità e l'altezza sono ricordate. È temporaneamente nascosto nelle modalità Layout e Inspector. Utilizzare i controlli della didascalia per chiudere o massimizzare il pannello. L'icona di avviso apre un elenco diagnostico scorrevole invece di un tooltip lungo.

Ogni nome dell'apparecchio appare solo sulla sua prima riga; i numeri di canale centrati, un primo canale in scatola e gli angoli di inizio / fine arrotondati identificano la sua estensione. **Declared offsets** è abilitato per impostazione predefinita per le definizioni ambigue per ispezionare byte esplicitamente provvisorie rispetto all'inizio primario: i confini tratteggiati e i punti interrogativi li distinguono e il conteggio provvisorio è separato dall'occupazione e dai conflitti confermati. Questa opzione non ripara le interruzioni, la riscrittura dei file o la spanna in un altro universo. I contorni di selezione e hover rimangono sincronizzati con la tabella dell'apparecchio e i visualizzatori, utilizzando la selezione ciana del tavolo e i colori del mouse verde senza cambiare i colori di riempimento del apparecchio. I nomi degli apparecchi sono audaci. Fai clic su un canale per selezionare il suo apparecchio (s) nella tabella e entrambi i visualizzatori; Ctrl-click aggiunge e Shift-click toggles. Un semplice clic su un canale gratuito cancella la selezione. Si applicano le preferenze di promozione di gruppo; i canali sovrapposti selezionano tutti gli apparecchi occupanti. La selezione non cambia mai gli indirizzi DMX. Spostare il puntatore su un canale patch o una riga di tabella del apparecchio evidenzia lo stesso apparecchio nella patch, nella tabella e nei visualizzatori; lasciando chiaro il hover mentre la selezione rimane ciano.

### Assegnare gli indirizzi primari trascinando

Attiva **Patch** sulla barra degli strumenti della scena e scegliere l'universo di destinazione. Trascinare un apparecchio dalla viewport 2D o 3D, dalla tabella Fixtures o da una cella a griglia occupata. Trascinare un apparecchio selezionato mantiene la selezione. Anche una cellula secondaria sposta solo l'incarico primario. Le interruzioni secondarie e le mappature di rete rimangono al loro posto.

Gli apparecchi seguono l'ordine di selezione. I gruppi espliciti si espandono in ordine infantile e i duplicati contano una volta. La cronologia mancante ricade all'ordine UUID. Ogni apparecchio riserva la sua campata primaria completa, comprese le lacune. Il primo deve adattarsi all'indirizzo di caduta esatto. I successivi apparecchi possono iniziare al canale 1 dell'universo successivo. Controllare l'intervallo sul badge prima di rilasciare. Tenere vicino a un bordo verticale per scorrere.

Il colore ambra indica il primo canale condiviso. Rilascia il pulsante del mouse per mantenere entrambi gli apparecchi su quel canale. Il rosso impedisce il rilascio, ad esempio in caso di occupazione incerta, apparecchio bloccato o modalità non risolta. Premi Esc o rilascia fuori dalla griglia per annullare. **Undo** ripristina l’intero gruppo di modifiche. Disattiva **Patch** per riprendere il normale trascinamento nella scena senza chiudere la griglia. Lo strumento si disattiva chiudendo la griglia o uscendo dalla scena.
