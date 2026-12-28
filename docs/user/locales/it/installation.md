# Installazione

Scarica Perastage dal [sito ufficiale](https://perastage.luismaperamato.com/#download), dove trovi i pacchetti per ogni piattaforma e le note di rilascio. Se i metadati non sono disponibili, consulta l’[ultima versione su GitHub](https://github.com/PeramatoG/Perastage/releases/latest). I pacchetti disponibili possono variare tra le versioni.

## Windows

**Utenti di Microsoft Store**

Aggiorna Perastage tramite [Microsoft Store](https://apps.microsoft.com/detail/9NM4CFTK4H6Z). Se la versione 1.7.0 dello Store propone un aggiornamento da GitHub, ignora il programma di installazione autonomo. I passaggi seguenti per Windows riguardano le installazioni dirette.

1. Scarica il programma di installazione ufficiale x64 ed esegui il file di installazione.
2. Windows SmartScreen può mettere in guardia su un'app non riconosciuta. Verificare che il file provenga dalla versione ufficiale. Se vi fidate, scegliete **More info → Run anyway**, quando disponibile.
3. Completa l'installazione e il lancio di Perastage dalla scorciatoia installata.

Non disabilitare Windows Defender o SmartScreen.

## macOS

1. Scegli **macOS 15 — Apple Silicon (Compatibility Build)** per macOS 15 o **macOS 26 — Apple Silicon** per macOS 26. Entrambi i build prendono di mira ARM64; i Mac Intel non sono supportati da questi pacchetti.
2. Aprire il DMG e trascinare Perastage in Applicazioni.
3. Prova a lanciare Perastage.
4. Le build attuali non sono firmate o autenticate da Apple. Se Gatekeeper blocca l'app perché lo sviluppatore non può essere verificato e ti fidi del download ufficiale, usa **System Settings → Privacy & Security → Open Anyway**, quando disponibile.

Vedi [Guida di Apple sull’apertura delle app in modo sicuro](https://support.apple.com/en-us/102445). Mantenere Gatekeeper abilitato.

### Risoluzione avanzata dei problemi di macOS

Alcune versioni di macOS potrebbero dire che l'app è danneggiata. Scaricalo di nuovo dal rilascio ufficiale prima. Solo dopo aver verificato la sua fonte ufficiale e aver fiducia nel file, gli utenti avanzati possono eseguire:

```bash
xattr -dr com.apple.quarantine /Applications/Perastage.app
```

Questo rimuove ricorsivamente la quarantena da questa app e bypassa il controllo Gatekeeper basato sulla quarantena per questo. Non verifica l'app o la riparazione della corruzione. Non usarlo mai su un download non attendibile o rimuovere la quarantena a livello globale.

## AppImage di Linux

1. Scarica l'AppImage x86_64. Usa un sistema x86_64 compatibile con Ubuntu 22.04 o versioni successive.
2. Nella cartella di download, rendilo eseguibile:

```bash
chmod +x Perastage-*.AppImage
```

3. Aprire l'AppImage per lanciare Perastage. AppImage normalmente non richiede installazione.

## Arch Linux (sperimentale)

Il pacchetto nativo x86_64 è sperimentale. Nella cartella contenente il pacchetto scaricato, installarlo con:

```bash
sudo pacman -U ./Perastage-*-arch-x86_64.pkg.tar.zst
```

Quindi avviare Perastage dal menu dell'applicazione.

## La tua libreria modificabile

Usa **Tools → Open user library folder** per trovare dizionari scritti, profili di apparecchi e altri contenuti della libreria. Su Windows l'impostazione predefinita è `%LOCALAPPDATA%\Perastage\library\`.

Tenere il back up dei contenuti della libreria personalizzati. I valori predefiniti in bundle riempiono i file della biblioteca utente mancanti senza sovrascrivere i file esistenti; modifica la copia dell'utente piuttosto che la directory di installazione.

Per problemi di lancio, importazione o contenuti mancanti, vedere [Risoluzione dei problemi](troubleshooting.md). Le istruzioni di costruzione della fonte appartengono al [guida alla costruzione degli sviluppatori](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/build.md).
