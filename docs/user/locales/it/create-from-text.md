# Crea da testo

Usa **Tools → Create from text** per trasformare il testo in stile rider in una scena di partenza. Rivedere il risultato generato prima di utilizzarlo come documentazione dello spettacolo.

## Dati di ingresso e procedura

testo incollato, `.txt` file e `.pdf` i file sono supportati; i PDF hanno il loro testo estratto prima di analizzare.

1. Apri **Tools → Create from text** e incollare il testo o caricare un file del rider.
2. Scegli **Apply filter** per pulire le linee dei candidati, quindi rivedere e modificare il testo filtrato.
3. Scegli **Create**.
4. Se **Resolve fixture types** apre perché le definizioni dei apparecchi richiedono una risoluzione, riesaminano le risoluzioni proposte e scelgono **Resolve and create** per confermare il piano e iniziare eventuali download selezionati.

## Identificazione del tipo di apparecchio

I tipi conosciuti utilizzano il dizionario dell'apparecchio attivo. Per tipi irrisolti, rivedere i suggerimenti GDTF Share memorizzati nella cache, utilizzare **Use suggested** per una forte partita, oppure **Search...** per scegliere un profilo. È possibile correggere un tipo nella tabella e cancellare **Create** per omettere gli apparecchi di quella fila pur conservando altri elementi del rider.

L'apertura della revisione non richiede l'accesso. Un primo catalogo di acquisizione o download può richiederlo. Le mappature accettate vengono ricordate per i piloti successivi solo dopo la conferma. La cancellazione prima della creazione lascia invariati i contenuti della scena e le mappature del dizionario.

### Profilo generico di riserva

**Use generic** fornisce un ripiego di un'importazione senza salvare una mappatura fittizia. Un catalogo assente, l'accesso annullato o il guasto della rete consentono ancora la creazione Generica. Scaricare, convalida, modalità, autenticazione o errori di dizionario recuperabili ricade solo per il tipo interessato; l'importazione rimanente continua.

### Modalità DMX

Scegliere la modalità prevista in modo esplicito quando un profilo ha diverse modalità. Fare doppio clic sul **Mode** cellula per rivedere le scelte. I suggerimenti senza una modalità scelta utilizzano un ripiego Generico. Le modifiche confermate in modalità dizionario vengono salvate dopo **Resolve and create**.

## Contenuto creato e regole di analisi

A seconda del testo, il flusso di lavoro crea apparecchi, tralicci, paranchi/motori e oggetti di scena come schermi. Le voci di controllo schermo/video non sono trattate come apparecchi di illuminazione.

I modelli utili comprendono le quantità (`12 Spot`), linee combinate (`8 Wash + 4 Beam`), posizioni quali `LX1`, `FLOOR` e `SIDES`, e truss/pipe o voci di paranco. Importazione del rider [preferenze](preferences.md#importazione) controllare il patching automatico, l'organizzazione del livello e il posizionamento LX predefinito.

Usa Aggiungi americana → Barra di illuminazione o digita `1 PIPE 14m PARA LX1`. Fai doppio clic sulla riga delle americane per modificare lunghezza, diametro esterno e spessore opzionale in mm. Inizio asse e proiettori restano fermi. I vecchi cilindri restano oggetti. I metadati Perastage consentono la modifica in PSTG e MVR. La geometria non certifica la portata.

## Completamento automatico e convalida

L'editor suggerisce parole chiave comuni e termini del dizionario locale. Utilizzare Up/Down per navigare, Inserire o Tab per accettare, e Esc per chiudere i suggerimenti.

Dopo la creazione, controllare le tabelle di Fixtures, Trusses, Supports e Objects, le modalità DMX e la patch. Verificare il posizionamento in [2D e 3D](views.md), salvare PSTG e [esportazione MVR](opening-mvr-files.md#esporta-mvr) se necessario.

Per i contratti dettagliati di analisi e collocamento, vedere [Regole da testo a scena](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/text_to_scene_rules.md).
