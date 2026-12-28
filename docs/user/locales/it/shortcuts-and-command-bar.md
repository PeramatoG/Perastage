# Scorciatoie e barra dei comandi

Questa pagina di riferimento consolida i flussi di lavoro più pratici di tastiera, mouse e barra di comando dall'aiuto in-app in modo da poter lavorare più velocemente senza lasciare la shell dei documenti.

## Modifica della scena

- `Ctrl+X`: tagliare gli apparecchi, le tralicci, i supporti e gli oggetti della scena selezionati.
- `Ctrl+C`: copiare gli elementi di scena selezionati.
- `Ctrl+V`: incolla elementi di scena copiati nel progetto corrente.

Questi comandi supportano selezioni miste e sono disponibili anche dal **Edit** menu. Quando un campo di testo o una cella della tabella viene modificata, le stesse chiavi mantengono il loro comportamento di modifica del testo nativo.

## Scorciatoie globali

| Scorciatoia | Azione |
| --- | --- |
| `Ctrl+N` | Nuovo progetto |
| `Ctrl+L` | Carica progetto |
| `Ctrl+S` | Salva progetto |
| `Ctrl+Q` | Chiudi applicazione |
| `Ctrl+Z / Ctrl+Y` | Annulla / Ripeti |
| `Del` | Elimina selezione |
| `Ctrl+G` | Gruppo la selezione attiva trasversali |
| `Ctrl+U` | Ungruppo oggetti selezionati dal proprio gruppo diretto |
| `F1` | Apri aiuto |
| `Ctrl+Alt+D` / `Ctrl+Shift+D` | Distribuire gli apparecchi sulla traliccio / tra i punti |
| `P` / `R` | Focus Console e prefill `pos ` / `rot ` widget modificabili esterni |
| `F` | Focus Console e prefill `fixture ` (widget modificabili esterni) |
| `1 / 2 / 3 / 4` | Passare a Apparecchi / Tratte / Supporti / Oggetti |

## Scorciatoie del visualizzatore

| Scorciatoia | Azione |
| --- | --- |
| `Z` | Fit view (visore 2D/3D focalizzato) |
| `NumPad1` | Vista frontale |
| `NumPad3` | Vista laterale/destra |
| `NumPad7` | Vista dall'alto |
| `NumPad5` | Reimpostare l'orientamento della fotocamera 3D |
| `Arrow keys` (3D) | Fotocamera orbitale |
| `Shift + Arrow keys` (3D) | Telecamera del pan |
| `Alt + Arrow keys` (2D/3D) | Zoom in/out |
| `Arrow keys` (2D) | Pan vista |

## Scorciatoie della vista Layout

| Scorciatoia | Azione |
| --- | --- |
| `Delete` | Elimina elemento di layout selezionato |
| `Z` | Vista del layout Fit |

## Scorciatoie di ingresso della console

| Scorciatoia | Azione |
| --- | --- |
| `Esc` | Esci da prompt e riabilita le scorciatoie delle app |
| `Up / Down` | Navigare nella cronologia dei comandi |
| `Home` | Passa all'avvio dell'input (dopo prompt) |
| `Left / Backspace` | Non può muoversi prima del prompt |

## Scorciatoie per mouse (3D visualizzatore)

| Azione | Risultato |
| --- | --- |
| Trascinamento sinistro | Fotocamera orbitale |
| Shift + trascinamento sinistro o trascinamento centrale | Telecamera del pan |
| Ruota del mouse | Zoom in/out |
| Clicca a sinistra | Selezionare il apparecchio/truss/object sotto il cursore |
| Shift/Ctrl + clic sinistro | Selezione toggle |
| Ctrl + trascinamento sinistro | Rettangolo selezionare |
| Etichetta dell'apparecchio a doppio clic | Finestra di dialogo a patch di apparecchio aperto |

## Uso rapido della barra dei comandi

1. Concentra la barra dei comandi.
2. Al di fuori dei widget modificabili, utilizzare `P`, `R`, oppure `F` per mettere a fuoco e preriempire la Console.
3. Modifica il testo del comando.
4. Eseguire e verificare il risultato in tabelle/visualizzati.
5. Riutilizzare la cronologia dei comandi per i cambiamenti ripetitivi.

## CLI sperimentale

A partire da 1.7.0, Perastage include uno sperimentale `perastage-cli` per l'automazione e flussi di lavoro avanzati. Eseguirlo in un terminale:

| Piattaforma | Esempio |
| --- | --- |
| Windows (PowerShell, installazione predefinita) | `& "C:\Program Files\Perastage\perastage-cli.exe" --help` |
| macOS (app installata in Applicazioni) | `/Applications/Perastage.app/Contents/MacOS/perastage-cli --help` |
| Linux AppImage (sostituisci il nome del file con il tuo download) | `./Perastage-1.7.0-x86_64.AppImage --cli --help` |
| Arch Linux | `perastage-cli --help` |

Usa `--version` per verificare la versione installata. Windows e macOS non aggiungono la CLI a PATH. I comandi e le opzioni rimangono in inglese. `inspect` legge i file senza cambiarli; `scene` richiede un file di output separato e non sovrascrive mai la sua fonte; `live` si collega solo a un'istanza locale in esecuzione di Perastage tramite loopback. Sperimentale si riferisce al sostegno e alla maturità di stabilità; le regole di convalida e atomoticità esistenti si applicano ancora. La versione autonoma include l’adattatore MCP. Per una grammatica dettagliata, vedi [Sviluppatore CLI](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/cli.md).

## MCP

**Accesso locale CLI/MCP sperimentale**

In Preferenze → Interfaccia → Controllo esterno verifica l’installazione e copia la configurazione per un client locale attendibile. Attiva l’accesso locale, scegli **Autorizza ora** e prova la lettura con `live_scene_summary`. Se la porta 49155 è occupata, controlla le altre istanze.

L’accesso è disattivato all’avvio. La prima autorizzazione consente solo la lettura. Cambiare permessi revoca subito l’accesso. Autorizza separatamente le modifiche alla scena e GDTF Share. Per importare o sostituire fixture servono entrambi i permessi. Autorizza di nuovo il client.

Revoca l’accesso dopo l’uso. Disattivare l’accesso locale arresta subito il servizio anche se annulli le preferenze. Autorizza di nuovo dopo il cambio di progetto o il riavvio. Chiudere la chat non revoca l’accesso. La configurazione contiene il percorso del file privato. Altri programmi dello stesso account possono leggerlo. Non condividerne il contenuto.

Identifica la scena aperta con `live_build_context`. Scegli i GDTF locali con `live_build_assets`, verifica la modalità e controlla l’anteprima degli apparecchi o delle campate di traliccio prima di crearli. Puoi anche aggiungere tubi e schermi video, organizzare gli oggetti e assegnare separatamente gli indirizzi DMX. Aggiorna il contesto dopo ogni modifica. Ogni gruppo di modifiche si annulla in un solo passaggio.

Scegli Codex (config.toml), Claude Desktop, VS Code, LM Studio o JSON generico. Copia la configurazione nel file indicato e riavvia il client locale. Puoi copiarla anche con l’accesso disattivato.

<!-- PERASTAGE_CONSOLE_HELP_BEGIN -->

## Comandi console (frequenti e utili)

### Comandi di selezione

| Comando | Descrizione |
| --- | --- |
| `clear` | Cancellare le selezioni di apparecchi, tralicci e oggetti |
| `f ...` | Selezionare gli apparecchi per ID |
| `t ...` | Selezionare le tralicci per numero di unità (sdraina prima la selezione delle tralicci) |

Esempi di sintassi di selezione:

- ID singolo: `f 12`
- Gamma: `f 1-5`, `f 1 thru 5`, `f 1 t 5`
- Aggiungere/rimuovere: `f + 10 - 3`
- Misto: `f 1 3 5 7-9`

### Comandi di posizione e rotazione

| Comando | Descrizione |
| --- | --- |
| `pos x <values>` | Impostare le posizioni X |
| `pos y <values>` | Impostare le posizioni Y |
| `pos z <values>` | Impostare posizioni Z |
| `pos <x>,<y>,<z>` | Impostare X/Y/Z insieme |
| `x <values>` / `y <values>` / `z <values>` | Scorciatoie di asse per `pos` |
| `rot x <values>` / `rot y <values>` / `rot z <values>` | Impostare il rotolo/pitch/yaw |
| `rot x\|y\|z <values> --group` o `--g` | Ruotare la selezione completa come un unico gruppo |

Note:

- I valori di posizione della console e le coordinate pivot utilizzano i misuratori; i valori di rotazione utilizzano i gradi.
- Un valore si applica a tutti gli elementi selezionati.
- Due valori si distribuiscono linearmente dall'inizio alla fine attraverso la selezione; `t` e `thru` sono accettati come separatori di gamma opzionali, quindi `pos x -7 t 7`, `pos x -7 thru 7`, e `pos x -7 7` sono equivalenti.
- Usa `++` / `--` per gli offset relativi. I valori compatti e distanziati sono entrambi accettati, ad esempio `pos x ++1.5`, `pos x ++ 1.5`, `pos z --1`, e `pos z -- 1`.
- Segue movimento raggruppato [Selezione & preferenze di movimento](preferences.md#selezione-e-movimento).
- Perno di rotazione del gruppo in default al centro di selezione della casella di legame.
- È possibile sovrascrivere il pivot con un trailing `x,y,z` tripletto, per esempio `rot y ++45 --g -2.5,0,0`.

### Sistemi di riferimento delle trasformazioni

Gli assi del mondo sono l'impostazione predefinita per le trasformazioni della barra dei comandi. I comandi di posizione e rotazione relativi possono optare per gli assi locali con `--local` o `-l`:

```text
f 1
pos x ++ 1
pos x ++ 1 --local
rot y ++ 45
rot y ++ 45 -l
rot z ++ 30 --group --local
```

I modificatori di Transform-space influiscono sulle operazioni incrementali (`++` e `--`). Le posizioni assolute utilizzano le coordinate mondiali. Le rotazioni assolute modificano gli angoli di Eulero del mondo in gradi utilizzando Rz × Ry × Rx. X è Roll, Y è Pitch e Z è Yaw. Gli angoli positivi seguono la regola di destra, quindi +90 ° intorno a Z gira +X verso +Y. I progetti esistenti mantengono il loro orientamento fisico. Gli angoli visualizzati possono cambiare e gli script che utilizzano valori di rotazione precedenti potrebbero essere necessari aggiornamenti. Il **Local Axes** Il pulsante della barra degli strumenti è persistente e influenza solo le trasformazioni della viewport. La cronologia della barra dei comandi e gli script vengono eseguiti indipendentemente da quello stato della barra degli strumenti.

<!-- PERASTAGE_CONSOLE_HELP_END -->

## Focus e comportamento prioritario

- Le scorciatoie vengono bloccate durante la digitazione in campi/cellule di testo modificabili.
- Le scorciatoie dei visualizzatori vengono eseguite nel visualizzatore attualmente focalizzato.
- Le scorciatoie di dialogo-locali rimangono locali a tale dialogo.

## Crea da dialogo di testo scorciatoie locali

| Scorciatoia | Azione |
| --- | --- |
| `↑` / `↓` | Muoviti attraverso suggerimenti |
| `Enter` o `Tab` | Accettare il suggerimento selezionato |
| `Esc` | Chiudi suggerimenti senza chiudere la finestra di dialogo |

Per la modifica delle pagine e i controlli del mouse di layout, vedere [Layout e PDF](layouts.md).
