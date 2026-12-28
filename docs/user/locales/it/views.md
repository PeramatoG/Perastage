# Viste

Usa il 3D per controllare le relazioni e gli orientamenti spaziali e il 2D per controllare piani, posizioni e leggibilità. Mostra i riquadri dei visualizzatori nascosti da **View**.

## Navigatore della scena

Apri **View → Scene Navigator** per mostrare il pannello agganciabile. **Layers** mantiene la visibilità esistente del livello e i controlli a livello attivo. **Classes**, **Groups** e **Positions** Ognuno ha un campo di ricerca e un **Actions** menu. La ricerca cambia solo le righe nel pannello. La ricerca di gruppo continua a corrispondere agli antenati delle righe.

Ogni scheda ha pulsanti dell'icona per aggiungere, rinominare, eliminare e aprire **Actions**. In Gruppi, il pulsante di eliminazione non raggruppa e mantiene gli oggetti. Scegli **View Members...** in Azioni per vedere nomi, tipi e UUID. Una sintesi di gruppo comprende anche membri di gruppi nidificati.

Usa **Assign Scene Selection** per assegnare una classe MVR o una posizione di sospensione. Seleziona **Unclassified** o **Unassigned** per cancellare quella relazione. **Select Members** sostituisce la selezione della scena con i membri modificabili. I nomi possono ripetersi, quindi controlla l'UUID mostrato per la definizione selezionata. Riassegnare o cancellare i membri prima di eliminare una definizione. I riferimenti MVR conservati possono impedire la cancellazione. Nelle visualizzazioni dei dati, scegliere il **Organization** preimpostato da mostrare **Class** e **Parent Group**. Fare doppio clic **Class** o **Hang Pos** per assegnarlo da UUID. **Parent Group** mostra il genitore immediato.

Il menu di gruppo separa la selezione di un gruppo, selezionando i suoi figli diretti e selezionando oggetti discendenti. **Ungroup** mantiene i contenuti in vigore e li promuove al genitore del gruppo. **Remove Scene Selection from Groups** sposta gli oggetti selezionati nel loro livello nelle stesse posizioni mondiali. Le modifiche di gruppo mantengono gli oggetti sul livello corrente.

Rigging calcola i totali separatamente per ogni posizione UUID. Se i dati legacy sono ambigui, i totali interessati non sono disponibili e i carichi automatici sono lasciati invariati. Uso **Resolve Extra Weight…** in Rigging per assegnare un peso extra legacy a una posizione. I carichi manuali esistenti vengono conservati.

Fai doppio clic nella colonna **Active** per scegliere il livello di destinazione di nuovi oggetti e quote. Il segno di spunta verde indica il livello attivo. **No Layer** è una destinazione valida. Ctrl/Cmd-click o Shift-click per selezionare più livelli senza modificare il livello di creazione. Elimina rimuove quei livelli e il loro contenuto insieme. Gli livelli bloccati e il livello no sono protetti. Undo ripristina il lotto.

Fare doppio clic su un apparecchio in entrambi i visualizzatori per modificare il nome, il livello, l'ID e l'indirizzo in un unico passaggio. Spostare un apparecchio raggruppato su un altro livello richiede la conferma. Fare clic con il pulsante destro del mouse sugli apparecchi in uno dei visualizzatori o nella tabella Fixtures per **Replace fixtures...**.

In Livelli, **No Layer** Resta prima di tutto. Utilizzare il menu di azione Layers per **Show all layers** o **Hide all layers**, compreso No Layer. Entrambe le azioni possono essere annullate.

Usa **Show entire scene** dal menu di azione in qualsiasi scheda Navigatore per cancellare anche il filtro di tipo Fissura di riepilogo. **Hide entire scene** nasconde tutti gli livelli.

Usa l'occhio in **Visible** per mostrare o nascondere uno livello. Usa il lucchetto in **Editable** per bloccarlo o sbloccarlo. Il nome viene oscurato quando il livello è nascosto o bloccato. Entrambi i controlli sono disponibili anche dal menu contestuale del livello.

Livelli, classi e posizioni mostrano separati **Visible** e **Editable** controlli sulle definizioni reali. Il menu Azioni di ogni scheda applica anche modifiche all'intera dimensione o all'intera scena. Mostrando la scena cancella il filtro di tipo Riepilogo del apparecchio. Sbloccare la scena lascia invariata la visibilità. I filtri interattivi della finestra sono separati dalla visibilità creata in un layout.

Visibile e modificabile sono le prime due colonne per impostazione predefinita in Layer, classi e posizioni. L'occhio dentro **Summary – Fixtures** controlli di visibilità di tipo a apparecchio. Gli oggetti bloccati visibili possono ancora essere selezionati e ispezionati. Non hanno un aggeggio di movimento e lo strumento di posizione mostra le loro coordinate come di sola lettura.

In Gruppi, utilizzare l’occhio e il lucchetto accanto ai dettagli del gruppo selezionato. Cambiano le bandiere del gruppo. I dettagli identificano eventuali restrizioni ereditarie. Righe di sintesi come **Unclassified** e **Unassigned** lasciare vuote le celle di accesso.

## Modifica delle selezioni nelle tabelle

Selezionare le righe e attivare la cella per modificare la selezione insieme. In **Dimensions**, una modifica a distanza mantiene ogni primo punto e muove il suo secondo punto lungo la propria direzione misurata. Attivare un livello, un colore, un carattere o una cella di scelta per modificare l'impostazione. Gli obiettivi protetti impediscono l'intera modifica. Uso **Undo** una volta per restituirlo.

In **Focus Points** e **Video**, attivare una cella di trasformazione di nome, livello, classe o mondo per modificare gli oggetti modellati. Uso **Inspect** per le impostazioni specifiche del apparecchio e i record di origine conservati. I campi numerici supportano l'input relativo come `++1` e range come `1 thru 5`. I campi di funzione mantengono queste espressioni come testo. Nei Supporti, **MVR Function** è indipendente dalla **Hoist function** classificazione.

## Punti di messa a fuoco e video

Apri **Focus Points** o **Video** in **Data Views**. Uso **Add**, **Add screen**, oppure **Add projector** e posizionare l'oggetto nella viewport attiva. I pulsanti di azione quadrati mostrano i loro nomi sul mouse. In **Focus Points**, fare clic su un marcatore in entrambe le visualizzazioni per selezionarlo. Trascinare il marcatore con cui spostarlo **Drag Move** abilitato e il punto sbloccato. I marcatori salvano come geometria nel progetto e viaggiano con file MVR esportati. Un nuovo schermo ha un viso da 2 × 1.125 m e una profondità di 50 mm. Uso **Object Properties** per modificare il nome, la trasformazione del mondo, la classe o il livello. Gli oggetti di scena ordinari esistenti rimangono **Objects**.

Selezionare uno o più apparecchi e aprire **Object Properties → Organization → Focus Point** per assegnare un punto esistente o scegliere **None**. L'assegnazione è un riferimento per l'interscambio e lascia inalterate le posizioni del apparecchio, le rotazioni e i valori DMX. Il **Focus Points** tabella mostra quanti apparecchi collegano a ciascun punto. **Select linked fixtures** seleziona i suoi apparecchi. Eliminare un punto di riferimento da quella tabella chiede prima di cancellare i link. Gli apparecchi dipendenti protetti impediscono la cancellazione.

Usa **Edit video sources** per modificare i metadati di origine standard o le proiezioni del proiettore. Scegliere un'origine File per copiare un file multimediale nelle risorse del progetto. NDI, CITP e i nomi dei apparecchi di acquisizione sono memorizzati come metadati. I apparecchi video sono per la pianificazione e lo scambio di file, senza riproduzione multimediale. I apparecchi importati complessi possono essere contrassegnati **Retained (read only)**. Controlla il loro record di origine in **Video**. Sono conservati in MVR e file di progetto, compresa la loro struttura di bambini autore. La tabella Video non calcola le impronte delle patch.

## Proprietà degli oggetti

Apri **View → Object Properties** nell'area di lavoro 2D o 3D. Selezionare gli oggetti da una viewport, una visualizzazione dati o un navigatore di scena. Il riquadro inizia nascosto. Puoi attraccarlo, farlo galleggiare o chiuderlo. Perastage ricorda la sua visibilità, il posizionamento e le sezioni collassate come impostazioni personali. La modalità layout mantiene il proprio riquadro Proprietà.

Modificare nomi e posizioni mondiali per apparecchi, tralicci, supporti e oggetti. La sezione Trasforma raggruppa X, Y e Z e mostra Roll, Pitch e Yaw su una riga separata. L'inserimento applica un valore digitato e Esc scarta una bozza. Utilizzare le frecce accanto a un campo per un passo di 0,001 m, 0,01 ft o 1°. Le frecce di posizione spostano ogni oggetto selezionato per la stessa quantità, preservando gli offset. La rotazione è modificabile per un oggetto. Scegliere una posizione di classe o di sospensione dal suo elenco a discesa quando disponibile. I nomi duplicati includono un identificatore in modo da poter scegliere la definizione corretta. Per un apparecchio modificabile, aprire **DMX and GDTF** per selezionare una modalità e modificare l'universo e il canale in una riga. Le frecce regolano ogni componente dell'indirizzo in modo indipendente. Inserisci 0 in entrambi i campi per decomprimere l'indirizzo primario. Il conteggio dei canali segue la modalità selezionata ed è di sola lettura. Usa le frecce accanto **Fixture ID** e **Unit Number** per far passare ogni identificatore in modo indipendente. Il **Layer** elenco sposta un oggetto selezionato in un livello diverso mantenendo la sua posizione mondiale. Lo spostamento di un oggetto raggruppato chiede prima di rimuoverlo dal gruppo.

Usa **Physical and Rigging** per modificare potenza e peso dell'apparecchio. Il peso segue le unità di massa selezionate. In **Appearance**, scegliere un colore di tipo o un filtro di colore MVR individuale di un apparecchio. Il pannello chiede prima di applicare potenza o peso ad altri apparecchi dello stesso tipo, o digitare il colore a apparecchi dello stesso tipo e modalità. I campi di testo ombreggiati sono di sola lettura.

Più selezioni mostrano campi comuni e identificano i valori misti. L'inserimento di un nuovo valore condiviso modifica l'intera selezione in un unico passaggio di Undo. Le righe di gruppo sono disponibili per l'ispezione. Gli oggetti bloccati rimangono leggibili e una selezione che include un oggetto protetto non può essere modificata come batch. I campi di sola lettura e i valori delle risorse non disponibili indicano ciò che il progetto corrente può fornire.

## Naviga e rivedi

In 3D, trascinare in orbita, Shift-drag o middle-drag in pan, e utilizzare la ruota per lo zoom. Fare clic con il pulsante destro del mouse e scegliere **Render style** per una presentazione diversa, compresa la colorazione di tipo, livello o universo.

In 2D, trascinare lo spazio vuoto per pan e utilizzare la ruota per ingrandire. Selezionare gli elementi della scena per incrociare le righe in Fixture, Tralicci, Supporti e Oggetti. Fare doppio clic su una cella all'interno di una multi-selezione per modificare la colonna per le righe selezionate.

## Menu di contesto

Fare clic con il pulsante destro del mouse su un elemento della scena per le sue azioni supportate. Offerta di apparecchi **Edit Fixture...**, **Edit DMX Patch...**, selezione per tipo o posizione corrispondente e **Position Tool**. Le tratte usano l'editor di tralicci esistente; gli oggetti primitivi supportati offrono il loro editor esistente e la conversione del modello, se disponibile. I supporti in 2D offrono le azioni di selezione applicabili e lo strumento di posizione. Il **Supports** tabella comprende tutti i supporti MVR, compresi i paranchi. Il riassunto li raggruppa con la loro funzione MVR ed elenca i supporti senza funzione separatamente. **Supports** e **Supports Weight** in Rigging sono totali per tutti i supporti in ogni posizione. La distribuzione del carico del paranco è disponibile separatamente.

Fare clic con il pulsante destro del mouse su un elemento già selezionato preserva la selezione completa e il suo ordine. I singoli editor agiscono sull'elemento cliccato. Gruppo, Ungroup, **Duplicate** ed Elimina utilizzare la selezione corrente. Scegli **Duplicate** per copiare la selezione e iniziare a inserirla in quella viewport. Clicca per posizionare la copia o fai clic con il pulsante destro del mouse per annullare il posizionamento. Fare clic con il pulsante destro del mouse su un elemento non selezionato per selezionarlo con il comportamento corrente del gruppo. La tabella attiva limita la raccolta a meno che **Cross-table Actions** è abilitato.

I menu spazio vuoto conservano la selezione e mantengono le scorciatoie di selezione di tipo/posizione. Il 3D mantiene anche **Render style** e **Export image...**. Escape respinge un menu senza modificare la scena. Un trascinamento non apre un menu. Durante il posizionamento continuo o la selezione del punto di linea, fare clic con il pulsante destro del mouse annulla l'operazione attiva. Le modifiche patch convalidano l'indirizzo, preservano le assegnazioni di rottura DMX e annullano come un'unica operazione; l'annullamento di un editor o l'accettazione di valori di patch invariati non aggiunge alcuna voce Undo. Gli editor di visualizzazione Layout solo per fotocamera non espongono l'editing del contesto della scena.

## Strumento di posizionamento

Apri **View → Position Tool** nell'area di lavoro 2D o 3D. Attrezza, galleggia, ridimensiona o nascondi lo stesso pannello; il suo posizionamento e la sua visibilità vengono salvati con l'area di lavoro. Senza selezione, i campi di coordinate sono disabilitati.

I campi a tre assi condividono una riga flessibile in un pannello ad altezza compatta. Il pannello è mostrato di default sotto Riepilogo nella barra laterale destra in 2D e 3D. Le frecce accanto ad ogni asse spostano ogni bersaglio efficace di 1 mm per clic in unità metriche o 0,01 piedi in unità imperiali, preservando valori misti e precisione memorizzata. Ogni clic è inattivi.

X, Y e Z sono coordinate mondiali assolute del punto di inserimento. Modificare un campo e premere Invio o lasciare il campo per applicarlo; gli altri assi, la rotazione e la scala rimangono invariati. Escape annulla una modifica non impegnata. Ogni modifica completata è un passaggio di Undo. L'input non valido o vuoto non muove nulla.

Per più selezioni, le coordinate condivise appaiono normalmente e le coordinate miste sono vuote. L'inserimento di un valore assegna tale coordinata assoluta a ogni target efficace in modo indipendente. I bambini raggruppati seguono **Selection & Movement** preferenze.

Piccoli quadrati rossi segnano i punti di inserimento efficaci nel visualizzatore 2D interattivo in Top, Bottom, Front e Side viste. Rimangono delle stesse dimensioni dello schermo e sono esclusi dalle catture, dai layout stampati e dalle esportazioni. Non ci sono marcatori in 3D.

Le unità di distanza seguono **Preferences → Units**: metri con tre decimali, o il formato dei piedi imperiali esistenti. I suffissi unitari e i piedi/pollici di ingresso sono accettati. Il arrotondamento del display non modifica le posizioni memorizzate.

## Spostare e selezionare

- **Drag Move** abilita il trascinamento a pulsante sinistro delle selezioni di scena; è disabilitato per impostazione predefinita.
- **Axis Lock** vincola il movimento. La disabilitazione consente il movimento o il movimento 2D libero su un piano rivolto verso la fotocamera in 3D.
- **Local Axes** cambia gli assi di trasformazione di viewport.
- **Magnet** scatta ancoraggi compatibili durante lo spostamento o l'inserimento di elementi.
- In 3D, passando e facendo clic considera solo la categoria della tabella attiva per impostazione predefinita. Ad esempio, una traliccio che attraversa un apparecchio sullo schermo non può intercettare un plettro in Apparecchi.
- **Cross-table Actions** consente agli strumenti di viewport di indirizzare i tipi di oggetti oltre la tabella attiva; è disabilitato per impostazione predefinita.

Segue movimento raggruppato [Selezione & preferenze di movimento](preferences.md#selezione-e-movimento). Rivedere la posizione finale in entrambe le visualizzazioni e utilizzare Undo, se necessario.

Vedi [Scorciatoie e barra dei comandi](shortcuts-and-command-bar.md) per l'ingresso di tastiera, mouse e Console. Per pagine stampabili, utilizzare [Layout e PDF](layouts.md).

## Etichette degli apparecchi

Fare clic con il pulsante destro del mouse su un apparecchio modificabile in 2D, 3D o nella tabella Fixtures e scegliere **Edit Fixture Labels...**. Fare clic con il pulsante destro del mouse su un apparecchio selezionato mantiene la selezione. In un editor di visualizzazioni Layout questo cambia solo la sua presentazione locale. È anche possibile aprire l'editor in Impostazioni 2D View.

**Auto Zoom** si adatta al simbolo e al testo visibile, compresi i contorni. Girare la ruota sopra l'anteprima per ingrandire il puntatore o trascinare con il pulsante centrale in padella. Entrambi i gesti disabilitano il montaggio automatico. **Fit View** incornicia tutto una volta. Controllare **Auto Zoom** per riprendere l'installazione dopo le modifiche. La fotocamera si blocca durante un'etichetta trascina. Trascinare solo l'etichetta selezionata con il pulsante sinistro cambia i suoi offset.

Premere Invio in un campo numerico per aggiornare la bozza e continuare a modificare. Set **Rotation** separatamente per ogni campo e visualizzazione. Gli angoli positivi ruotano in senso antiorario sull'ancoraggio allineato dopo aver applicato gli offset. Anche i gradi negativi e frazionari funzionano. Le vecchie viste di fondo ereditano Side fino a quando non sono personalizzate. I punti salienti della prospettiva utilizzano gli angoli superiori nello spazio dello schermo.

Scegli **Project defaults** o **Selected project fixtures**, quindi scegliere Top, Front, Side o Bottom e controllare i campi necessari. L'anteprima utilizza un simbolo di progetto/GDTF risolto quando disponibile; un segnaposto contrassegnato appare diversamente. Per più apparecchi, l'anteprima mostra il primo apparecchio e le modifiche influenzano l'intera selezione.

L'elenco raggruppa i campi per identità (nome, Fixture ID, MVR Fixture ID, numero di unità, tipo, produttore, categoria), DMX (indirizzo, modalità, ingombro), organizzazione (livello, classe, gruppo immediato, posizione di appeso, punto di messa a fuoco) e dati tecnici (funzione, filtro colore, peso e potenza). Solo i tre campi originali ereditano la visibilità legacy. Selezionare una riga per stilizzarla e selezionare la casella per visualizzarla. I valori mancanti non lasciano alcun testo. Un Focus Point collegato può essere nascosto e ancora chiamato.

Fixture ID mantiene l'ID di selezione numerica. MVR Fixture ID mostra il testo di origine. L'impronta utilizza l'interruzione primaria convalidata della modalità selezionata. **Function** è modificabile per gli apparecchi sbloccati in Proprietà e come colonna di partite opzionali. Color Filter mostra il colore MVR scritto in esagonale, indipendente dal colore del piano. Non identifica un gel commerciale.

I profili di layout sovrascrivono gli stili di progetto. Una finestra può sovrascrivere il profilo e quindi ignorare i singoli apparecchi. I nuovi campi richiedono un lettore di presentazione della versione 5. Tieni un backup prima di utilizzare stili estesi con versioni precedenti.

Ogni campo supporta la visibilità, regolare o audace in Perastage, Noto Serif, Source Sans 3 o Noto Sans Mono, dimensioni frazionarie del metro di scena, colore, un ancoraggio legato al simbolo, allineamento e offset X / Y numerici. Ogni campo ha un interruttore di contorno indipendente, colore e spessore nei metri della scena; l'anteprima, il visualizzatore e il PDF utilizzano gli stessi glifi posizionati. L'auracolo sullo schermo e il contorno PDF seguono questi glifi. Nuovi stili di default a un raggio di 0,004 m. Sullo schermo queste mappe a un alone one-framebuffer-pixel, indipendente dallo zoom; valori maggiori aumentano proporzionalmente il suo peso dello schermo. L'anteprima dell'editor utilizza lo stesso criterio pixel, inclusa la conversione ad alto DPI. PDF mantiene il raggio fisico scritto in metri di scena. I valori di spessore risparmiati vengono mantenuti. I nomi degli apparecchi mantengono la rottura tradizionale dopo ogni due parole delimitate dallo spazio, anche dopo aver spostato o disegnato il campo Nome; questa regola di compatibilità è attualmente fissa. La modifica di una proprietà dell'inchiostro preserva la posizione visualizzata e la precisione offset memorizzata completa. La Y positiva si muove verso l'alto. Trascinare il testo selezionato nell'anteprima per posizionarlo; Escape annulla il gesto. Gli sfondi bianchi / scuri influenzano solo l'anteprima, con contorni luminosi solo display su sfondi scuri. **Apply** aggiorna la viewport 2D visibile mentre la finestra di dialogo rimane aperta e commette un passaggio di Undo; **OK** si applica e chiude; **Cancel** scarta le modifiche dall'ultimo Applica. **Reset to Default** cancella gli override dell'ambito corrente: gli apparecchi selezionati ereditano le impostazioni predefinite del progetto, mentre le impostazioni predefinite del progetto ritornano alla configurazione legacy esistente. Applicare il reset per conservarlo.

Aprire il selettore di caratteri e passare il mouse o utilizzare i tasti freccia per visualizzare in anteprima una famiglia. Clicca o premi **Enter** per inserire il carattere nella bozza. **Escape** o un clic esterno ripristina l'aspetto precedente della bozza.

L'apertura dell'editor non modifica le impostazioni. Scegli una famiglia installata in bundle o compatibile e usa Bold o Italic dove il viso è disponibile. L'editor, la finestra 2D e il layout condividono le posizioni e i contorni del glifo. Le dimensioni rimangono nei metri della scena. L'anteprima si adatta alla propria cornice, quindi il suo ingrandimento sullo schermo può differire. PDF export segnala tutte le sostituzioni di font richieste. Vedi [Caratteri installati e portabilità](layouts.md#caratteri-installati-e-portabilità) e [stili di etichette dell'apparecchio riutilizzabili](layouts.md#stili-riutilizzabili-per-etichette-degli-apparecchi).

## Allineamento degli oggetti della scena

Usa il condiviso **Alignment** barra degli strumenti nell'area di lavoro della scena 2D o 3D. Selezionare almeno due obiettivi di scena efficaci in un visualizzatore o nelle tabelle della scena. Scegli **Extents**, **First selected** o **Last selected**, quindi clicca **Align Top**, **Align Bottom**, **Align Left**, **Align Right**, **Center Horizontally** o **Center Vertically**. Il primo/ultimo si riferisce all'ordine di selezione tra i tipi di oggetto; il riferimento rimane fisso. Rimuovere e selezionare nuovamente un oggetto lo rende più nuovo. Le aggiunte sfuse utilizzano l'ordine UUID stabile, mentre l'ordinamento della tabella conserva l'ordine precedente.

In 2D gli indicatori X, Y e Z seguono la vista (XY per Top, XZ per Front e YZ per Side). In 3D selezionare un asse per muoversi lungo di esso o due per muoversi in quel piano mondiale. Con nessuno o tutti e tre selezionati, il drag gratuito segue lo schermo. L'opzione Axis Lock separata sceglie ancora automaticamente la direzione di trascinamento. Spegnerlo per il trascinamento gratuito. Il magnete salta gli scatti all'esterno degli assi consentiti. Se un piano è edge-on, orbita prima di trascinare. L'allineamento utilizza sempre un piano, a partire da XY e mantenendo l'ultimo piano quando gli attivati non ne specificano uno. Le visualizzazioni standard impostano anche il piano di allineamento a meno che non vengano selezionati due assi. L'allineamento conserva la terza coordinata, rotazione e scala.

Il panning 3D utilizza la profondità sotto il puntatore all'inizio del gesto, ricadendo al bersaglio della fotocamera su spazio vuoto.

I gruppi seguono le stesse preferenze di movimento del trascinamento; un gruppo e i suoi bambini selezionati non vengono mai spostati due volte.

Scegli **Align using geometric bounds** (default) per allineare i bordi e i centri fisici, oppure **Align using insertion points** per allineare le origini del mondo degli oggetti. Questi due pulsanti delle icone sono reciprocamente esclusivi e funzionano con ogni riferimento e piano. Con i riferimenti e i punti di inserimento di First/Last, Left/Right/Center producono orizzontalmente lo stesso risultato, così come Top/Bottom/Center verticalmente. Con le estensioni, le operazioni edge utilizzano la coordinata minima/massima dei punti selezionati e le operazioni di centro utilizzano il loro punto medio. Un gruppo promosso utilizza la propria origine mondiale, muovendo insieme i suoi discendenti. L'allineamento dei punti di inserzione non ha bisogno di geometria del modello; è una scelta esplicita, mai un ripiego automatico per i limiti mancanti.

Un allineamento modificato è un passo di Undo. Ripetere un'operazione già soddisfatta non crea storia. In modalità geometrica-lingotta, la geometria fisica mancante annulla l'intera operazione; vedere la diagnostica per l'UUID/risorsa interessata. I paranchi fittizi senza geometria fisica non possono essere allineati da estensioni. L'allineamento di layout non è incluso.

## Quote permanenti

Apri **Dimension Tool** accanto ai due strumenti di misura nella barra degli strumenti 2D. Il pulsante principale utilizza l'ultimo tipo, inizialmente allineato. La sua freccia e **Tools → Dimensions** offrire dimensioni orizzontali, verticali e allineate, **Manage Dimensions…**, e **Create Dimension from Measurement**. Fare clic sui due endpoint, passare per impostare l'offset della linea e fare clic per confermare. Tieni premuto Ctrl quando inserisci gli endpoint per accedere al centro di un elemento della scena. Premere Escape per annullare.

Usa **Manage Dimensions…** per aprire la tabella Dimensioni, comprese le voci nascoste. Selezionare una riga o selezionare l'annotazione visibile in uno visualizzatore mentre la scheda Dimensioni è attiva o Azioni Cross-table è abilitato. In 2D, trascinare l'estensione dell'estensione, spostare la linea di dimensione con l'impugnatura centrale o trascinare dal testo o una linea di estensione per spostare l'intera annotazione. In 3D, selezionare un'annotazione e modificarne le coordinate in **Object Properties**. L'inserimento di una distanza misurata mantiene il primo punto e regola il secondo all'interno del piano di misura. Le coordinate e l'aspetto possono anche essere modificate nella tabella o nelle proprietà. I valori misti sono indicati esplicitamente. Copia, incolla, duplica ed elimina supporta le selezioni di dimensioni native, con un passaggio Undo per modifica accettata.

Misure principali XY, misure anteriori XZ e misure laterali YZ. Le dimensioni orizzontali e verticali utilizzano un asse. Le dimensioni allineate utilizzano la distanza prevista tra entrambi i punti. Lo spostamento o l'eliminazione di un oggetto utilizzato per lo snapping lascia gli endpoint in posizione.

Le nuove quote usano il livello attivo. Puoi riassegnarle nella tabella o nelle proprietà degli oggetti. I livelli bloccati proteggono le modifiche. Toggle dimension rendering in modo indipendente attraverso **Show Dimensions** in 2D, **View → Show Dimensions in 3D**, e ogni viewport di Layout. Le dimensioni visibili sono incluse nei PDF vettoriali applicabili e PSTG salva le annotazioni con il progetto. Lo scambio MVR li omette.
