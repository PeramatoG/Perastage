# Aprire file MVR

## Aprire o importare

Usa **File → Import MVR...** e scegli:

- **Open as new project** per sostituire la scena dopo i soliti controlli di progetto non salvati.
- **Merge into current project** per aggiungere contenuti mantenendo il lavoro esistente.

Aprire un `.mvr` direttamente attraverso l'avvio o un'associazione di file del sistema operativo supportato lo apre come un nuovo progetto. L'annullamento della scelta di importazione lascia invariato il progetto attuale.

Rivedere la scena importata in [2D/3D](views.md) e le tabelle Fixtures, Trusses, Supports e Objects. Usa il [Ispettore](inspector.md) di esaminare un pacchetto senza importarlo.

## Trascinare e rilasciare in una viewport della scena

Trascina i file dal file manager del tuo sistema nel **2D Viewport** o **3D Viewport**.

- **3DS / GLB / OBJ** Trascina i modelli separatamente dagli altri file. Conferma ogni posizionamento nella vista di destinazione. Il progetto copia le risorse locali e converte OBJ in GLB. Mantieni le dipendenze nella cartella del modello.
- **TXT / PDF** Trascina un solo file per verificarlo e modificarlo in Crea da testo. Solo Applica crea gli oggetti. I PDF scansionati richiedono un livello di testo.
- **GDTF** apre **Add Fixture** con il posizionamento continuo abilitato. Confermare le impostazioni, quindi fare clic nella viewport di ricezione per posizionare ogni apparecchio. Premere Escape o fare clic con il pulsante destro del mouse per completare e rimuovere l'anteprima non posizionata. Chiaro **Place continuously in the viewer** per utilizzare una quantità fissa. Il progetto conserva la propria copia della definizione.
- **MVR** apre la scelta normale di aprire come nuovo progetto o di fondersi nel progetto attuale. Gli oggetti importati mantengono le loro coordinate originali.
- **PSTG** apre il progetto, con il solito prompt di salvataggio quando il progetto corrente ha modifiche.

Rilascia un file di progetto alla volta o rilascia diversi GDTF insieme. Dopo ogni flusso di lavoro GDTF, scegliere se continuare con il file successivo o annullare il resto. Gli apparecchi già posizionati rimangono sulla scena. Terminare qualsiasi posizionamento attivo prima di iniziare un'altra goccia.
Le proprietà mostrano la geometria delle quote e le distanze misurate al millimetro più vicino. I piedi decimali sono approssimativi. Seleziona un solo schermo video modificabile per cambiarne larghezza, altezza o profondità in Geometria senza spostarlo.

## Unire i conflitti

Quando gli UUID si scontrano, scegliere se creare nuovi UUID per gli oggetti in arrivo (il predefinito, mantenere entrambe le scene), sostituire gli oggetti di progetto corrispondenti o saltare gli oggetti in collisione in arrivo.

Quando un nome di tipo del apparecchio si riferisce a una diversa definizione o modalità GDTF, scegliere la definizione corrente del progetto, mantenere la definizione importata sotto un tipo rinominato o annullare l'unione. Una fusione annullata o fallita ripristina il progetto corrente.

Gli indirizzi patch DMX duplicati sono avvisi non bloccanti nella Console. Rivedere e correggere la patch dopo la fusione.

## Livelli

I livelli importati mantengono i loro UUID MVR, inclusi livelli e livelli senza nome con lo stesso nome. L'elenco dei livelli aggiunge un UUID alle etichette quando necessario per distinguere questi livelli. Rinominare un livello mantiene i suoi oggetti assegnati ad esso ed esporta preserva il nome del livello scritto indipendentemente da quell'etichetta di visualizzazione.

Le elevazioni dello livello MVR autore vengono mantenute durante il salvataggio e la riapertura di un progetto o l'esportazione di MVR. Gli oggetti mantengono il loro posizionamento mondiale quando si raggruppano o si spostano tra i livelli. La rotazione e la scala del livello non sono supportate da MVR 1.6.

## Risorse e storage di progetti

I GDTF, i simboli e i modelli importati vengono conservati con risorse di progetto in modo che possano essere risolti dopo il salvataggio e la riapertura. Verificare i profili e le modalità mancanti prima dell'esportazione; vedere [Download GDTF](gdtf-download.md) e [Risoluzione dei problemi](troubleshooting.md).

Salvare il lavoro in corso come `.pstg`, che preserva il contesto del progetto Perastage, i layout e i simboli del progetto. MVR è il formato di scambio. Perastage memorizza i propri metadati di scambio in UserData compatibili con gli standard e di proprietà dell'applicazione; altre applicazioni potrebbero non conservare tali metadati.

Gli oggetti FocusPoint importati con geometria diretta mantengono le loro identità, trasformano e fissano i collegamenti Focus attraverso il salvataggio/riapertura del progetto e l'esportazione di MVR. Le definizioni standard di classe e i collegamenti di classificazione sugli oggetti supportati vengono conservati su livelli, salvataggio/riapertura del progetto, esportazione e unione di MVR, incluse le classi non utilizzate. I nomi delle classi sono conservati; non ci sono ancora controlli di visibilità della classe. Le definizioni di MVR Symdef e le istanze di simbolo nidificate conservano nomi, UUID, riferimenti condivisi e posizionamenti di geometria, incluse le definizioni non utilizzate. I dati VideoScreen e Projector, i supporti basati su file e i bambini di oggetti parametrici sopravvivono alla normale esportazione MVR di salvataggio/riapertura e Canonica PSTG anche se non hanno un editor. Le texture del modello e altre dipendenze relative viaggiano con il loro modello; l'archivio importato rimane invariato. La modifica della geometria di un'istanza mantiene la sua definizione originale e conferisce all'istanza modificata una definizione separata.

Gli UUID a oggetti importati ripetuti vengono riparati per occorrenza mantenendo istanze, posizionamenti e assegnazioni di classe separate. I campi GDTF opzionali Vuoti sono normalizzati. Un binding opzionale completo Truss/Support GDTF viene omesso con un avviso, comprese eventuali assegnazioni di rete che dipendono da esso; la geometria e gli indirizzi DMX rimangono. Rivedere i dettagli di avviso di log ed esportazione. L'MVR importato non viene mai sovrascritto da queste operazioni.

Le anomalie di importazione recuperabili vengono riparate su una copia dell'esportazione. Le relazioni e le risorse non valide o non disponibili vengono omesse solo se necessario, con avvisi precisi nei dettagli di esportazione del registro e MVR. Un profilo di apparecchio richiesto mancante può utilizzare un cubo provvisorio. La sua impronta DMX è sconosciuta. Il riferimento di origine, la modalità e gli indirizzi rimangono disponibili. Controlla la coda di download per le modalità irrisolte e scegli il profilo corretto prima di utilizzare la patch. Avvertimenti e prove sul campo originali sopravvivono alla riapertura; i byte di asset mancanti richiedono ancora il pacchetto di origine originale. Il risparmio non cambia mai l'MVR importato. Vedere il [rapporto sulla copertura dell'integrità dei dati](https://github.com/PeramatoG/Perastage/blob/main/docs/audits/mvr-1.6-data-integrity-and-roundtrip.md) per la copertura di interscambio verificata.

I valori di FixtureID, FixtureIDNumeric e UnitNumber conservano la presenza opzionale, lo zero e i duplicati. I numeri interi validi oltre l'intervallo numerico dell'editor sono conservati come testo standard senza rinumerazione implicita. Le modifiche esplicite rimangono possibili. I campi di origine malformati sono divulgati individualmente.

## Risarcimento del progetto

Se un salvataggio normale non riesce, Perastage tenta di salvare il lavoro corrente in un separato `.recovery.pstg` file e mostra il suo percorso completo. Il file di progetto precedente rimane invariato e la sessione di modifica rimane non salvata. Aprire il file mostrato nel messaggio con **File → Open**, poi utilizzare **Save As** per creare un progetto normale una volta risolto il problema segnalato. Se mancava già una risorsa di riferimento, trovare il file originale e ripristinare il collegamento.

Se un salvataggio regolare riporta le riparazioni della scena, riaprire il progetto salvato per continuare a modificare con la scena riparata. Il registro diagnostico elenca le riparazioni.

## Esporta MVR

1. Scegli **File → Export MVR...**.
2. Scegli una destinazione; il nome del file suggerito utilizza il nome del progetto quando disponibile.
3. Esportare e controllare il risultato nella domanda di ricezione.

[Preferenze](preferences.md#importazione-ed-esportazione-mvr) offre un'opzione di compatibilità tra tregue-geometria. I simboli del progetto salvati in PSTG non vengono esportati in MVR o GDTF incorporati.

L'esportazione normale utilizza sempre l'MVR canonico, corrispondente `scene.mvr` salvati in PSTG per lo stesso stato di scena. Per creare un file alternativo, abilitare **Use compatibility export for this file** nella finestra di dialogo di esportazione e scegliere la rappresentazione. La preferenza salvata suggerisce questa scelta; non abilita automaticamente l'esportazione di compatibilità. Direct Geometry3D espande i riferimenti Symbol/Symdef senza modificare la scena del progetto o i suoi identificatori.

Dopo l’importazione puoi lavorare nella scena con il riepilogo aperto. Scegli **Dettagli** per leggere i singoli avvisi. Gli errori gravi interrompono l’importazione e conservano la scena precedente. Annullando la coda GDTF mantieni i profili originali o le alternative esistenti.
