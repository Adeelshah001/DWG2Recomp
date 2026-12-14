> [!NOTE]
> **Dichiarazione sull'uso dell'IA:** questo progetto di ricompilazione è stato sviluppato interamente utilizzando l'IA.

<p align="center">
  <img src="assets/logo.png" alt="Dynasty Warriors: Gundam 2" width="700">
</p>
<p align="center"><a href="README.md">English</a> · <a href="README.fr.md">Français</a> · <a href="README.de.md">Deutsch</a> · <strong>Italiano</strong> · <a href="README.es.md">Español</a> · <a href="README.ja.md">日本語</a></p>
<p align="center">Una ricompilazione di Dynasty Warriors: Gundam 2 e Gundam Musou 2 per PC Windows.</p>
<p align="center"><a href="https://github.com/Adeelshah001/DWG2Recomp/releases/latest"><strong>Scarica l'ultima versione</strong></a></p>
<p align="center"><a href="https://ko-fi.com/adeelshah"><img src="kofi-banner.png" alt="Sostienimi su Ko-fi" width="300"></a></p>

## Funzionalità

- **Gioca a tutte le regioni in una sola installazione:** Supporta le copie Xbox 360 USA, Europa (*Dynasty Warriors: Gundam 2*) e Giappone (*Gundam Musou 2*), con selettore dell'edizione compatibile con controller e salvataggi separati per edizione.
- **Menu Recomp in gioco (6 lingue):** Si apre in qualsiasi momento con **L2**, **LT**, il **touchpad PS5** o **F1** in inglese, francese, tedesco, italiano, spagnolo o giapponese, con schede laterali, finestre unificate per Comandi e conferme, riquadri esterni opachi al 100% per rimanere leggibili sopra i menu di gioco, suoni originali del menu opzionali, Pausa/Riavvia/Esci, cambio edizione e aggiornamenti con un clic.
- **Obiettivi e recupero locale:** Scheda **Obiettivi** dedicata nel Menu Recomp con tracciamento locale e recupero dei progressi nelle edizioni USA, Europa e Giappone.
- **Pacchetto Texture 2D HD 4× opzionale:** Scarica e attiva/disattiva istantaneamente il pacchetto completo 4× Anime 6B ripulito (~1,3 GB, consigliato sopra i 720p nativi) da **Menu Recomp > Schermo > Texture 2D HD**, con atlanti HUD, menu e dialoghi privi di sbavature ai bordi; le grafiche 2D condivise funzionano automaticamente su Giappone (*Gundam Musou 2*), mentre i testi solo giapponesi restano nativi.
- **Doppio audio e cambio lingua dei filmati:** Combina liberamente voci e filmati in inglese o giapponese quando nella cartella `game` è presente una seconda immagine disco regionale.
- **Risoluzione HD e opzioni frame rate:** Scalatura in tempo reale **720p / 1440p / 4K** con passaggio pulito verso il basso da 1440p/4K a missione in corso, VSync, contatore FPS, menu più fluidi a 60 FPS e modalità sperimentale **>60 FPS**.
- **Campo visivo (FOV) ampliato:** Cursore **FOV regolabile da +0% a +100%** con visibilità estesa per mantenere pulite le inquadrature più ampie.
- **Modalità Turbo:** Opzione sperimentale **+10% velocità di battaglia** per combattimenti più rapidi.
- **Comandi e icone controller personalizzati:** Rimappatura completa per tastiera e gamepad, più 8 stili di icone (**PS3, PS4, PS5, Xbox 360, Xbox One, Xbox Series, Switch, Tastiera**) con rilevamento automatico.
- **Amicizia reciproca:** Rispecchia aumenti e cali di affinità tra piloti in entrambe le direzioni, facendo avanzare insieme entrambe le schede (Attiva consigliata, disattiva per impostazione predefinita).
- **Opzioni di comodità e launcher:** Interruttore **Salvataggio automatico** post-missione (disattivalo per proteggere i salvataggi temporanei), caricamento automatico all'avvio, salto dei loghi iniziali, **Esci dal gioco** diretto dalla schermata del titolo, collegamento sul Desktop alla prima installazione e gestione più pulita del focus durante gli aggiornamenti.

## Anteprima delle funzionalità

<table>
  <tr>
    <th width="50%">Uscire dal gioco dalla schermata del titolo</th>
    <th width="50%">Menu Recomp</th>
  </tr>
  <tr>
    <td width="50%"><img src="assets/features/quit-game.png" alt="Conferma di uscita dal gioco" width="100%"></td>
    <td width="50%"><img src="assets/features/graphics-options.png" alt="Impostazioni grafiche durante il gioco" width="100%"></td>
  </tr>
  <tr>
    <th colspan="2">Campo visivo: dal valore predefinito a +100% (+50% mostrato)</th>
  </tr>
  <tr>
    <td colspan="2"><img src="assets/features/fov.gif" alt="Dimostrazione della regolazione del campo visivo" width="100%"></td>
  </tr>
</table>

## Requisiti

- Windows 10 o 11, a 64 bit.
- Una CPU x86-64-v3 e una GPU compatibile con DirectX 12.
- Le tue **immagini ISO originali Xbox 360 USA, Europa (*Dynasty Warriors: Gundam 2*) o Giappone (*Gundam Musou 2*)**, ottenute legalmente. Gli aggiornamenti dei titoli e le immagini modificate non sono supportati da questa build.
- Una cartella locale con permessi di scrittura con spazio sufficiente per i dati importati del gioco e i file temporanei di configurazione.

Non è incluso alcun file del gioco. Non è necessario installare separatamente strumenti di sviluppo o un SDK. I requisiti minimi di prestazioni sono ancora in fase di verifica.

## Avvio rapido

1. Scarica **DWG2Recomp.zip** dall'[ultima versione](https://github.com/Adeelshah001/DWG2Recomp/releases/latest).
2. Estrai l'intero ZIP in una cartella con permessi di scrittura. Mantieni tutti i file nella stessa cartella.
3. Se vuoi, inserisci le tue ISO Xbox 360 USA, Europa o Giappone compatibili nella cartella **game** (inserisci anche una seconda ISO regionale per il doppio audio o per passare tra *Dynasty Warriors: Gundam 2* e *Gundam Musou 2*), quindi avvia **DWG2R.exe**. Se non viene trovata un'ISO compatibile, la procedura di configurazione ti chiederà di selezionarla.
4. Attendi il completamento dell'importazione e della preparazione iniziali. Gli avvii successivi riutilizzano il gioco già preparato.
5. Premi **L2**, **LT**, il **touchpad PS5** o **F1** per aprire il menu Recomp.

Salva tramite i menu del gioco prima di uscire o riavviare. I salvataggi e le impostazioni rimangono nell'installazione locale. Dalla v0.8.2 in poi, usa **Menu Recomp > Cerca aggiornamenti**. Le versioni precedenti usano **Help > Check for Updates**. Salva i progressi prima di accettare la richiesta di chiusura e installazione. Gli aggiornamenti compatibili mantengono l'eseguibile preparato o riutilizzano le parti compilate nella cache. Le modifiche al compilatore o alle interfacce condivise possono ancora richiedere una preparazione più completa.

## Compilazione dal codice sorgente

Il launcher, il livello host, gli script e le patch dell'SDK sono tutti disponibili qui. **Non è incluso alcun contenuto del gioco e non è mai necessario averne nella copia di lavoro del repository**: l'eseguibile del gioco viene generato sul computer che dispone di un'ISO compatibile.

- [BUILDING.md](BUILDING.md) - catena di strumenti, versione specificata dell'SDK ReXGlue e i tre percorsi di compilazione (solo launcher, runtime locale, pacchetto per i giocatori).
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) - come interagiscono la ricompilazione, la cache di preparazione e il sistema di aggiornamento.
- [AGENTS.md](AGENTS.md) - le stesse informazioni organizzate per gli assistenti di programmazione basati sull'IA.

Conserva le tue ISO ottenute legalmente al di fuori di Git. Non includere nei commit dati del gioco, codice del gioco generato, oggetti compilati, cache, salvataggi o log.

## Crea un fork, compila e pubblica i tuoi aggiornamenti

1. **Crea un fork e clonalo.** Seleziona **Fork** su GitHub e clona il tuo fork. Parti da `main` per il codice sorgente attuale o da un tag di release per una versione specifica.
2. **Compila e verifica.** Segui [BUILDING.md](BUILDING.md). Il launcher si compila su Windows senza SDK o file del gioco. Per modificare il codice nativo, usa la versione specificata dell'SDK ReXGlue, la catena di strumenti documentata e la tua copia compatibile Xbox 360 USA, Europa o Giappone. Esegui i test in un'installazione separata con una copia del salvataggio.
3. **Indirizza il sistema di aggiornamento al tuo fork.** Imposta `UpdateService.Repository` in [launcher/UpdateService.cs](launcher/UpdateService.cs) su `your-account/your-fork`, aggiorna la versione del launcher per la tua release e ricompila. Fornisci prima ai tester questo launcher configurato per il fork, affinché **Cerca aggiornamenti** legga le release del tuo fork.
4. **Crea il pacchetto e pubblica.** Usa [il percorso di compilazione del pacchetto per i giocatori](BUILDING.md#path-3--player-package) per assemblare i file di preparazione portabili. Usa lo ZIP della release del progetto originale come riferimento per la struttura e il manifesto di aggiornamento. Attualmente il processo completo di creazione dei pacchetti di release è gestito dai responsabili del progetto, quindi assemblare soltanto la capsula non produce uno ZIP pronto per il sistema di aggiornamento. Pubblica una release GitHub sul tuo fork con un tag più recente rispetto alla versione del fork installata e allega esattamente uno ZIP completo per i giocatori chiamato `DWG2Recomp.zip` o `DWG2Recomp-<version>-player.zip`. Per usare il canale di aggiornamento predefinito, lascia disattivata l'opzione prerelease di GitHub. Includi il codice sorgente corrispondente del progetto e le note di licenza, ma non i file del gioco né il codice del gioco generato. Verifica **Cerca aggiornamenti** da una versione precedente del tuo fork prima di condividerla.

## Contribuire

Segnalazioni di bug, correzioni e nuove funzionalità sono benvenute; leggi prima [CONTRIBUTING.md](CONTRIBUTING.md). In breve: non includere contenuti del gioco nel repository, mantieni funzionanti i salvataggi e le impostazioni esistenti dei giocatori e indica chiaramente cosa hai testato su hardware reale.

## Licenza

Il codice sorgente originale di questo progetto (livello host, launcher, script e patch dell'SDK) è distribuito con licenza **GNU General Public License v3.0**; consulta [LICENSE](LICENSE). È la stessa licenza degli altri progetti di ricompilazione Xbox 360 su cui si basa questo lavoro.

Realizzato con [ReXGlue](https://github.com/rexglue/rexglue-sdk), che si basa su [Xenia](https://github.com/xenia-project/xenia). I componenti di terze parti inclusi mantengono le proprie licenze (BSD-3-Clause, MIT e altre); consulta le [note di licenza](THIRD_PARTY_LICENSE.txt). Queste note sono obbligatorie e si applicano a qualsiasi build distribuita.

Questo è un progetto amatoriale non ufficiale. Il gioco originale, il logo e i marchi appartengono ai rispettivi titolari dei diritti. Questo progetto non concede alcun diritto sui contenuti originali del gioco e non distribuisce qui codice, risorse o eseguibili del gioco.
