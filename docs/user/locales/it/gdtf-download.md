# Download GDTF

Usa **Tools → Download GDTF** per trovare e scaricare i profili dell'apparecchio da GDTF Share. Il caricamento e il download del catalogo online richiedono un account GDTF Share e una connessione Internet.

**Selected GDTF** mostra il produttore, l'apparecchio e la modalità DMX. Selezionare una riga per vedere la sua **Revision ID** nel pannello dei dettagli. La finestra di dialogo salva si apre dopo il trasferimento in modo che possa suggerire il nome inviato da GDTF Share. Se il server non fornisce alcun nome di file utilizzabile, Perastage suggerisce un nome leggibile dal produttore e dal modello.

**Model File** mostra il nome del pacchetto indipendentemente dalla memorizzazione interna. Cambiare modalità lascia il pacchetto intatto. L'esportazione MVR utilizza nomi di file portatili e aggiunge un suffisso quando i nomi si scontrano. Conservare un PSTG per conservare i nomi originali e le informazioni di revisione anche quando si esporta senza UserData esteso.

In **Resolve GDTF source conflicts**, scorrere per rivedere elenchi lunghi. Il registro delle applicazioni registra la fonte del catalogo e le decisioni corrispondenti. Con l'inferenza abilitata al di fuori di una rigorosa corrispondenza, un produttore corrispondente, FixtureTypeID, identità del modello, nome breve dichiarato, modalità e ingombro può identificare una revisione da scaricare per la convalida. Il profilo scaricato deve comunque passare il modello completo e i controlli di compatibilità.

In **Preferences → GDTF**, scegliere la priorità di revisione, abbinando la severità, il comportamento di revisione e il livello di dettaglio. L'ultima revisione compatibile è preferita per impostazione predefinita. Le ricerche per soli produttori escludono i caricatori sconosciuti. Un conteggio dei canali uguale da solo non stabilisce la compatibilità della modalità. Il catalogo temporaneo è utilizzabile offline per meno di 24 ore. I profili salvati nei progetti o nelle librerie non scadono.

Per impostazione predefinita, il salvataggio del progetto ricorda le sostituzioni a modalità singola convalidate esplicitamente confermate nel dizionario dell'apparecchio. I legami contrastanti sono lasciati invariati. Questa opzione può essere disattivata. Alimentato da [GDTF](https://gdtf-share.com/).

## Trova un profilo

1. Apri **Tools → Download GDTF**. Un catalogo memorizzato nella cache utilizzabile si apre immediatamente; senza uno, accedi per caricare il catalogo. La cancellazione dell'accesso iniziale annulla l'operazione.
2. Ricerca per nome del produttore, dell'apparecchio, dell'UUID, della revisione o della modalità DMX. Tutte le parole di ricerca devono corrispondere, in qualsiasi ordine; i filtri di fabbricazione e di apparecchio restringono i risultati.
3. Seleziona una revisione e rivedi il suo creatore, date, dimensioni, identificatori e modalità DMX con impronte di canale prima del download.
4. Scarica il profilo selezionato e controlla la definizione e la modalità del apparecchio nel tuo progetto o dizionario.

## Navigazione cache e offline

Un catalogo fresco viene riutilizzato per due ore. Gli aggiornamenti dei dati memorizzati nella cache stantia in background durante la navigazione rimangono disponibili; un aggiornamento non riuscito mantiene i risultati memorizzati nella cache utilizzabili. La navigazione in cache funziona offline senza accesso. I download richiedono l'autenticazione online e attendere che un aggiornamento attivo finisca.

Un download fallito o annullato conserva un profilo di destinazione esistente.

## Credenziali e profili locali

Le password utilizzano il negozio di credenziali sicuro del sistema operativo quando disponibile. Se il runtime store non è disponibile, Perastage avvisa e può utilizzare le credenziali per l'operazione corrente senza persistere la password. Potrebbe essere necessario inserirlo di nuovo in una sessione successiva. Il nome utente può essere ricordato come un suggerimento di accesso.

Usa **Tools → Edit dictionaries** per gestire le mappature dei profili e **Tools → Open user library folder** per trovare contenuti locali. Vedi [risoluzione dei problemi delle credenziali](troubleshooting.md#credenziali-di-gdtf-share) se le password non vengono conservate.

## Risolvere i profili durante un'importazione MVR

Continua a utilizzare la finestra di dialogo sorgente MVR/App/Download. Scegliere Download apre la coda di importazione con suggerimenti di catalogo sicuri e MVR o fallback di applicazioni disponibili. Selezionare una riga per ispezionare le revisioni classificate e gli avvisi di compatibilità. Puoi cambiare anche le file di successo. **OK** rimane abilitato mentre la coda è inattivo: elabora le selezioni in sospeso e si chiude quando finiscono. Durante le analisi e i download è disabilitato. Nuovi fallimenti o scelte irrisolte mantengono la coda aperta per la revisione. Non c'è un pulsante di applicazione separato. Le scelte accettate si applicano a ogni istanza di quel tipo di apparecchio.

Scegliere **Download** richiede un file di repository quando c'è una corrispondenza modello non ambigua, anche se il nome della modalità MVR differisce dal catalogo. Per esempio, `DMX Mode` non impedisce il download di ELP PAR con `Basic` e `Compact` modalità. La modalità DMX viene assegnata automaticamente dopo il download, senza una conferma di scelta o compatibilità. La priorità è: il nome della modalità MVR (ignorando caso, spazi e punteggiatura), una modalità unica con il conteggio dei canali del profilo originale, quindi una modalità unica dedotta da una spaziatura ripetuta della patch uguale quando tale conteggio è sconosciuto. I dettagli mostrano quali prove sono state utilizzate. Selezionando un altro candidato del catalogo o utilizzando la ricerca a catalogo completo segue la stessa assegnazione automatica della modalità; le modalità di catalogo mancanti vengono risolte dal pacchetto scaricato.

**Preferences → GDTF → Preselect and apply best matches requiring review** è abilitato per impostazione predefinita. A **Review required** riga mostra il profilo e la modalità suggeriti, con l'ID di revisione in dettaglio. Per esempio, un importato `Mode 2` può suggerire `Mode2: Full 1Group 16bit`. Rivedere la selezione o scegliere un'altra fonte. **OK** scarica le revisioni mancanti e controlla il pacchetto effettivo prima di applicarlo. Questi suggerimenti non chiudono mai automaticamente la coda o creano mappature del dizionario confermate. Disabilitare l'opzione per mantenere la precedente selezione di ripiego. Si applicano ancora l'abbinamento rigoroso e l'impostazione di inferenza.

Quando si esaminano le corrispondenze, la coda può ignorare le etichette di imballaggio come `Boxed` se il produttore e il modello sono d'accordo. Può proporre una modalità con un canale in più quando la patch lo supporta. La spaziatura ripetuta viene misurata separatamente in ogni universo. Un singolo divario può supportare un profilo con una sola modalità. Controlla il suggerimento prima di premere **OK**. Gli indirizzi DMX rimangono invariati.

Se la console aggiunge il modo DMX al nome della famiglia, la coda può proporre una variante ottica che corrisponde al produttore, al modo e al numero di canali. Per un modo numerico come `8` con otto canali, viene preferito il modo nativo rispetto a un’emulazione esplicita. Verifica le funzioni dei canali prima di accettare. Con la preselezione attiva, in caso di parità viene proposto sempre lo stesso modello o modo compatibile con un avviso di verifica. Puoi cambiarlo prima di confermare.

La selezione di una revisione carica il relativo GDTF. I selettori del modo sono disattivati durante il download e la verifica. Scegli un modo del file o cambia sorgente prima di premere **OK**. La coda riutilizza i download ed elimina le copie inutilizzate alla chiusura. Una nota sulla lente alla fine del nome consente una proposta da verificare se produttore, modello base, modo e numero di canali coincidono.

Quando una console elenca due modelli alternativi e una modalità numerata, la coda può proporre un modello di catalogo compatibile per la revisione. Controllare la modalità prima di premere OK. Lo spazio tra gli indirizzi patchati è un suggerimento. Spazio insufficiente o indirizzi sovrapposti non impediscono l'assegnazione del profilo o spostare gli apparecchi ad altri indirizzi. Controllare la patch per i conflitti dopo l'importazione.

Se non è possibile proporre una modalità, il file rimane scaricato e il profilo e le modalità MVR originali rimangono selezionate. La fila spiega questo ripiego; **OK** può continuare senza scegliere una modalità. **Choose DMX mode...** rimane un override manuale opzionale. Diversi modi importati sono conservati piuttosto che collassati in uno.

Ogni riga si è reciprocamente esclusiva **MVR**, **Perastage** e **Selected file** caselle di controllo. Le fonti non disponibili sono disabilitate. MVR conserva le modalità di istanza importate; Perastage seleziona un profilo di libreria disponibile; File selezionato ripristina l'ultima scelta scaricata o locale. Tornare a un file scaricato riutilizza il suo pacchetto convalidato. **Downloaded; identical to original MVR** significa che i byte scaricati sono stati confrontati con il profilo incorporato e abbinati esattamente; un nome condiviso o FixtureTypeID non stabilisce l'uguaglianza dei file.

Usa **Search GDTF Share...** per selezionare una revisione dal browser completo del catalogo esistente, oppure **Load local GDTF...** per convalidare e copiare un profilo locale nelle risorse dell'importazione. I profili locali compatibili ricevono automaticamente anche una modalità quando le prove importate ne identificano una. In caso contrario, è disponibile una scelta di modalità manuale. Rivedere qualsiasi modello, modalità o differenze di impronta. Il file locale originale rimane invariato. Le sorgenti di ripiego disponibili possono essere selezionate esplicitamente dalla stessa riga.

L'opzione **Close GDTF download window automatically when finished** è disponibile solo in **Preferences → MVR Import/Export** e inadempienze a off. Con le scelte automatiche a tempo stretto e sicure completate, continua direttamente l'importazione. I risultati ambigui o falliti rimangono aperti per la revisione.

I nomi di file originali GDTF Share vengono decodificati una volta dalla risposta HTTP, inclusa la codifica `@` separatori. I nomi di file locali conservano i loro caratteri letterali.

La coda mostra l'attività di catalogo/accesso, il tempo trascorso, l'avanzamento dell'analisi per tipo di apparecchio e i byte di download. Green indica un download, un riutilizzo o una selezione locale di successo; l'ambra indica un MVR originale o un fallback dell'applicazione; il rosso indica un guasto o un profilo irrisolto.

I candidati elencano tutte le modalità disponibili e i loro conteggi dei canali. I metadati mancanti del catalogo sono mostrati come non disponibili, piuttosto che zero canali, e vengono aggiornati dal pacchetto effettivo dopo il download. La modalità importata e il numero di canali conosciuti appaiono nei dettagli. L'inferenza patch richiede almeno due intervalli adiacenti uguali nello stesso universo, senza indirizzi duplicati o non validi o apparecchi di intervento di un altro tipo. Non sovrascrive mai un conteggio originale del canale conosciuto o rompe un legame tra le modalità con la stessa impronta. Le lacune possono includere indirizzi non utilizzati e le impronte uguali non garantiscono funzioni di canale DMX uguali.

**Cancel**, **Escape** e il pulsante di chiusura della finestra arresta la coda e continua a importare con i profili e le modalità MVR originali per tutte le sue righe. Questo scarta tutte le sostituzioni di coda, inclusi i download completati e le selezioni locali. Uso **OK** per accettare i risultati.

**OK** anche retries scaricamenti falliti. Per continuare con un profilo originale dopo un guasto, seleziona il suo **MVR** fonte e stampa **OK**. Annullare l'autenticazione arresta i tentativi rimanenti senza ripetere la finestra di dialogo di accesso per ogni riga.

Le sostituzioni di file, file locali e di libreria applicative accettate vengono conservate con la scena. Salvataggio di un progetto incorpora i profili e le modalità selezionati nella sua `scene.mvr`; la riapertura e la successiva esportazione MVR non hanno bisogno di GDTF Share o della directory di download originale. Spostare il progetto salvato mantiene queste risorse con esso. Se un GDTF assegnato diventa non disponibile o non valido, il salvataggio/esportazione segnala un errore e conserva il file salvato precedente. Ripristinare quella risorsa selezionata o scegliere esplicitamente un altro profilo; Perastage non lo sostituisce silenziosamente con un manichino o la definizione importata originale.

La corrispondenza bilanciata può dedurre una modalità DMX compatibile. Le righe arancioni distinguono le modalità dedotte dalle scelte che richiedono la revisione. Disabilitare l'inferenza o richiedere un nuovo catalogo nelle preferenze GDTF. Per i lettori MVR rigorosi, salvare un PSTG prima e scegliere **Omit extended UserData** durante l'esportazione autonoma. Questo esclude i blocchi di provider popolati, inclusi i dati di terze parti, da tale copia.

## Sostituire i profili nella scena corrente

Selezionare i apparecchi modificabili nella tabella Fixtures o nel visualizzatore. Fare clic con il pulsante destro del mouse su un apparecchio selezionato e scegliere **Find replacement in GDTF Share...**. Il manuale **Replace fixtures...** comando è ancora disponibile. Diversi profili sorgente o modalità ottengono righe separate, anche quando il modello visualizzato è identico.

**Downloaded** conta i pacchetti. **Ready** conta le scelte convalidate per la coda. Scegli **Keep current** per saltare un gruppo, incluso un gruppo senza profilo. Controllare le modalità proposte prima di premere **OK**. Questo comando attende sempre la conferma. **Cancel** lascia inalterati gli attacchi. Una rottura incompatibile, un confine universale o una connessione di rete mantiene quell'istanza sul suo profilo attuale. Espandi i dettagli dei risultati per vedere gli UUID interessati. Uno **Undo** ripristina l'intero lotto.
