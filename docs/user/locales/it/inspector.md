# MVR / GDTF Inspector

Apri **View → Layout Views → MVR / GDTF Inspector** per esaminare l'istantanea del progetto attuale. Inspetto è di sola lettura: non modifica il progetto o il file ispezionato, modifica la selezione del progetto o contrassegna il progetto come modificato.

Passa il mouse sopra i pulsanti di azione quadrati per vedere i loro nomi. Trascinare il divisore verticale per allocare più spazio alla sorgente XML o all'anteprima.

## Scegli cosa ispezionare

- La visualizzazione attuale-progetto è un'istantanea, non una scena in continuo aggiornamento. Uso **Refresh** dopo la modifica per catturare l'ultimo stato del progetto.
- Usa **Open external...** per ispezionare un esterno `.mvr` o `.gdtf` senza importarlo.

## Sfoglia i contenuti MVR e GDTF

Per MVR, navigare nell'albero del pacchetto per ispezionare le voci dell'archivio o utilizzare l'albero della scena per esaminare gli oggetti della scena e i loro nomi, tipi e UUID. Attivare un GDTF incorporato per aprire la sua definizione di apparecchio, quindi tornare al MVR padre.

Per GDTF, rivedere l'identità, le informazioni fisiche e le revisioni di FixtureType. Selezionare una modalità DMX per ispezionare i propri canali, funzioni e set. Rivedi ruote, slot, filtri e riferimenti di risorse nelle pagine di dettaglio.

## Fonte e anteprima

Selezionare una risorsa del pacchetto per esaminarne la sorgente o l'anteprima. XML e testo normale appaiono in **Source**; SVG offre XML e un'anteprima renderizzata. Le immagini supportate e i modelli GLB/3DS appaiono in **Preview**. Le risorse non supportate o di grandi dimensioni rimangono elencate con uno stato di anteprima.

Utilizzare i controlli di ricerca, piegatura e copia di origine per esaminare XML. I documenti di grandi dimensioni possono iniziare con una visualizzazione limitata e offrire un'azione esplicita per caricare il testo completo. Trascina i divisori per il riquadro per fornire navigazione, origine, dettagli o anteprima più spazio.

## Problemi e diagnostica

**Issues** gruppi hanno segnalato problemi; **Diagnostics** fornisce maggiori dettagli per le indagini. Una limitazione di anteprima da sola non significa che il file non sia valido. L'ispettore non ripara i pacchetti né scarica risorse mancanti. Utilizzare i normali flussi di lavoro di modifica per le correzioni, oppure [esportare un rapporto diagnostico](troubleshooting.md#registri-e-rapporti-diagnostici) quando si segnala un problema.

## Potenza di progetto degli apparecchi

La potenza di apparecchio è il consumo massimo di input utilizzato per la pianificazione. Un valore mancante viene mostrato come **—** nell'editor e nella tabella dell'apparecchio; uno zero esplicitamente dichiarato rimane zero. Il potere del fascio è informativo e non sostituisce mai la potenza di ingresso mancante. La panoramica di GDTF mostra la fonte elettrica e il fascio informativo totale. Rivedere i problemi / diagnosi per input ambigui, dichiarazioni contrastanti o totali di Beam sopra il contributo dichiarato.

La potenza di modifica nell'editor o nella tabella del apparecchio normale crea una correzione del progetto per quell'apparecchio. I calcoli lo usano immediatamente e il salvataggio del PSTG lo preserva senza modificare l'archivio sorgente. Altre istanze mantengono i propri valori. Le correzioni esplicite dei documenti GDTF richiedono un campo elettrico sicuro esistente; Perastage conserva le informazioni del connettore e registra una revisione standard. Se non esiste un campo sicuro, mantenere la correzione nel progetto piuttosto che inventare un connettore o una topologia di input di accensione. Gli override di potenza del progetto non vengono automaticamente scritti in GDTF durante l'esportazione di MVR.

## Anteprime nell’editor degli apparecchi

Nell'Editor di correzione, l'anteprima inizia con **All fixture**. Selezionare una geometria per ispezionare il suo sottoalbero in modalità Solo; le istanze di modello ripetute rimangono scelte separate. La miniatura GDTF sotto di essa supporta la radice canonica PNG e SVG.

Sui simboli, selezionare un **Standard GDTF** Modello per vedere le sue risorse Top/Front/Side, le dimensioni e PrimitiveType. I tooltip mostrano percorsi, offset di inserimento e diagnostica. Una risorsa presente può avere un'anteprima non supportata. L'indipendente **Perastage project (PSTG)** gruppo mostra fissture-wide Top/Front/Side/Bottom, con provenienza distinta per gli override degli utenti. L'apertura di queste anteprime e la generazione di simboli di progetto preservano le risorse GDTF create.
