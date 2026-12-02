> [!NOTE]
> **Offenlegung der KI-Nutzung:** Dieses Rekompilierungsprojekt wurde vollständig mithilfe von KI entwickelt.

<p align="center">
  <img src="assets/logo.png" alt="Dynasty Warriors: Gundam 2" width="700">
</p>
<p align="center"><a href="README.md">English</a> · <a href="README.fr.md">Français</a> · <strong>Deutsch</strong> · <a href="README.it.md">Italiano</a> · <a href="README.es.md">Español</a> · <a href="README.ja.md">日本語</a></p>
<p align="center">Eine Rekompilierung von Dynasty Warriors: Gundam 2 für Windows-PCs.</p>
<p align="center"><a href="https://github.com/Adeelshah001/DWG2Recomp/releases/latest"><strong>Neueste Version herunterladen</strong></a></p>
<p align="center"><a href="https://ko-fi.com/adeelshah"><img src="kofi-banner.png" alt="Unterstütze mich auf Ko-fi" width="300"></a></p>

## Funktionen

- **Recomp-Menü:** lässt sich mit L2, LT, dem PS5-Touchpad oder F1 öffnen. Pausiere das Spiel, setze es fort oder bestätige den Neustart bzw. das Beenden über das Overlay.
- **Grafikoptionen:** Auflösungswechsel im laufenden Spiel zwischen 720p, 1440p und 2160p, Sichtfeldregler bis +100 %, VSync und FPS-Zähler. Die Bildausgabe über 60 FPS ist experimentell.
- **Individuelle Steuerung:** Tasten lassen sich neu belegen; Eingabesymbole für bis zu 8 Gerätetypen werden unterstützt (PS3, PS4, PS5, Xbox 360, Xbox One, Xbox Series, Switch, Tastatur).
- **Turbo-Modus:** Im Recomp-Menü unter Leistung wurde eine Option für den Turbo-Modus (+10 %) hinzugefügt. Sie erhöht die Geschwindigkeit im aktiven Kampf um 10 %, während Ton, Menüs, FMVs und Zwischensequenzen, die unter bestimmten Bedingungen ausgelöst werden mit normaler Geschwindigkeit laufen. Hinweis: Der Turbo-Modus ist sehr experimentell und wurde noch nicht umfassend in allen Missionen, Zwischensequenzen oder mit allen Zeitlimits getestet.
- **Sprachoptionen:** Englisch, Französisch, Deutsch, Italienisch und Spanisch. Ändere die Sprache im Recomp-Menü. Nach der Bestätigung erscheint der Hinweis **Neustart erforderlich**, und das Spiel startet direkt in der gewählten Sprache neu.
- **Wählbare Sprachausgabe:** [JP-ISO erforderlich] Lege die japanische ISO in den Ordner `game`. Dadurch kannst du auf japanische Stimmen umschalten (Neustart erforderlich). Japanische FMVs stehen zudem als zusätzlicher Download direkt im Recomp-Menü zur Verfügung.

## Funktionsvorschau

<table>
  <tr>
    <th width="50%">Spiel vom Titelbildschirm aus beenden</th>
    <th width="50%">Recomp-Menü</th>
  </tr>
  <tr>
    <td width="50%"><img src="assets/features/quit-game.png" alt="Bestätigung zum Beenden des Spiels" width="100%"></td>
    <td width="50%"><img src="assets/features/graphics-options.png" alt="Grafikeinstellungen im Spiel" width="100%"></td>
  </tr>
  <tr>
    <th colspan="2">Sichtfeld: Standard bis +100 % (+50 % gezeigt)</th>
  </tr>
  <tr>
    <td colspan="2"><img src="assets/features/fov.gif" alt="Demonstration des Sichtfeldreglers" width="100%"></td>
  </tr>
</table>

## Systemanforderungen

- Windows 10 oder 11, 64 Bit.
- Eine x86-64-v3-CPU und eine DirectX-12-fähige GPU.
- Deine eigene, legal erworbene, originale **ISO-Datei der US-Version für Xbox 360** von Dynasty Warriors: Gundam 2. ISO-Dateien aus anderen Regionen und modifizierte Abbilder werden von dieser Version nicht unterstützt.
- Ein beschreibbarer lokaler Ordner mit Platz für importierte Spieldaten und temporäre Installationsdateien.

Es sind keine Spieldateien enthalten. Separate Entwicklerwerkzeuge oder eine SDK-Installation sind nicht erforderlich. Die Mindestanforderungen an die Hardware werden noch anhand von Leistungstests ermittelt.

## Schnellstart

1. Lade **DWG2Recomp.zip** von der [neuesten Version](https://github.com/Adeelshah001/DWG2Recomp/releases/latest) herunter.
2. Entpacke die gesamte ZIP-Datei in einen beschreibbaren Ordner. Belasse alle enthaltenen Dateien im selben Ordner.
3. Lege optional deine unterstützte USA-Xbox-360-ISO in den Ordner **game** und starte **DWG2R.exe**. Wird dort keine unterstützte ISO gefunden, fordert dich die Einrichtung zur Auswahl auf.
4. Warte, bis der erstmalige Import und die Vorbereitung abgeschlossen sind. Bei späteren Starts wird das vorbereitete Spiel wiederverwendet.
5. Drücke **L2**, **LT** oder **F1**, um das Recomp-Menü zu öffnen.

Speichere über die Spielmenüs, bevor du das Spiel beendest oder neu startest. Spielstände und Einstellungen bleiben in deiner lokalen Installation. Verwende ab v0.8.2 **Recomp-Menü > Nach Updates suchen**. Ältere Versionen nutzen **Help > Check for Updates**. Speichere deinen Fortschritt, bevor du das Schließen und Installieren bestätigst. Kompatible Updates behalten die vorbereitete ausführbare Datei bei oder verwenden zwischengespeicherte kompilierte Teile erneut. Änderungen am Compiler oder an gemeinsamen Schnittstellen können weiterhin eine umfangreichere Vorbereitung erfordern.

## Aus dem Quellcode kompilieren

Launcher, Host-Schicht, Skripte und SDK-Patches sind hier vollständig enthalten. **Spielinhalte sind nicht enthalten und werden in einer Arbeitskopie des Repositorys auch nicht benötigt**: Die ausführbare Spieldatei wird auf dem Rechner erzeugt, auf dem eine unterstützte ISO vorhanden ist.

- [BUILDING.md](BUILDING.md) - Toolchain, festgelegte Version des ReXGlue SDK und die drei Build-Pfade (nur Launcher, lokale Laufzeitumgebung, Spielerpaket).
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) - Zusammenspiel von Rekompilierung, Vorbereitungscache und Updater.
- [AGENTS.md](AGENTS.md) - dieselben Informationen, für KI-Programmierassistenten aufbereitet.

Bewahre deine eigene legal erworbene USA-ISO außerhalb von Git auf. Übertrage keine Spieldaten, keinen generierten Spielcode, keine kompilierten Objektdateien, keine Caches, Spielstände oder Protokolle in das Repository.

## Fork erstellen, kompilieren und eigene Updates veröffentlichen

1. **Fork erstellen und klonen.** Wähle auf GitHub **Fork** und klone deinen Fork. Beginne mit `main` für den aktuellen Quellcode oder mit einem Release-Tag für eine bestimmte Version.
2. **Kompilieren und testen.** Folge [BUILDING.md](BUILDING.md). Der Launcher lässt sich unter Windows ohne SDK oder Spieldateien kompilieren. Für Änderungen am nativen Code verwende die festgelegte Version des ReXGlue SDK, die dokumentierte Toolchain und dein eigenes unterstütztes ISO-Abbild der US-Version für Xbox 360. Teste in einer separaten Installation mit einem kopierten Spielstand.
3. **Updater auf deinen Fork umstellen.** Setze `UpdateService.Repository` in [launcher/UpdateService.cs](launcher/UpdateService.cs) auf `your-account/your-fork`, aktualisiere die Launcher-Version für deine Veröffentlichung und kompiliere erneut. Gib Testern zuerst diesen für deinen Fork konfigurierten Launcher, damit **Nach Updates suchen** Veröffentlichungen aus deinem Fork abruft.
4. **Paket erstellen und veröffentlichen.** Verwende [den Build-Pfad für das Spielerpaket](BUILDING.md#path-3--player-package), um die portablen Vorbereitungsdateien zusammenzustellen. Nutze die Release-ZIP des Ursprungsprojekts als Referenz für den Aufbau und das Update-Manifest. Der vollständige Ablauf zur Erstellung von Release-Paketen liegt derzeit bei den Projektbetreuern; allein das Zusammenstellen der Kapsel ergibt daher keine vom Updater nutzbare ZIP-Datei. Veröffentliche ein GitHub-Release in deinem Fork mit einem neueren Tag als dem der installierten Fork-Version und hänge genau eine vollständige ZIP-Datei für Spieler namens `DWG2Recomp.zip` oder `DWG2Recomp-<version>-player.zip` an. Lass für den Standard-Updatekanal die GitHub-Option für Vorabversionen deaktiviert. Füge den zugehörigen Projektquellcode und die Lizenzhinweise bei, aber keine Spieldateien oder generierten Spielcode. Teste **Nach Updates suchen** aus einer älteren Version deines Forks, bevor du die Veröffentlichung weitergibst.

## Mitwirken

Fehlerberichte, Korrekturen und neue Funktionen sind willkommen; lies zuerst [CONTRIBUTING.md](CONTRIBUTING.md). Kurz gesagt: Halte Spielinhalte aus dem Repository heraus, stelle sicher, dass vorhandene Spielstände und Einstellungen weiterhin funktionieren, und beschreibe klar, was du auf echter Hardware getestet hast.

## Lizenz

Der eigene Quellcode dieses Projekts (Host-Schicht, Launcher, Skripte und SDK-Patches) steht unter der **GNU General Public License v3.0**; siehe [LICENSE](LICENSE). Dies ist dieselbe Lizenz wie bei den anderen Xbox-360-Rekompilierungsprojekten, auf denen diese Arbeit aufbaut.

Erstellt mit [ReXGlue](https://github.com/rexglue/rexglue-sdk), das auf [Xenia](https://github.com/xenia-project/xenia) basiert. Mitgelieferte Drittanbieterkomponenten behalten ihre eigenen Lizenzen (BSD-3-Clause, MIT und weitere); siehe [Lizenzhinweise](THIRD_PARTY_LICENSE.txt). Diese Hinweise sind verpflichtend und gelten für jede von dir verbreitete Version.

Dies ist ein inoffizielles Fanprojekt. Das Originalspiel, das Logo und die Marken gehören ihren jeweiligen Rechteinhabern. Dieses Projekt gewährt keine Rechte an den Originalspielinhalten und verbreitet hier weder Spielcode noch Spielressourcen oder ausführbare Spieldateien.
