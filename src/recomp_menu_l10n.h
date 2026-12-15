#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "input_config.h"
#include "prompt_control.h"

namespace dwg2::recomp_menu {

inline constexpr int kLangEnglish = 1;
inline constexpr int kLangJapanese = 2;
inline constexpr int kLangGerman = 3;
inline constexpr int kLangFrench = 4;
inline constexpr int kLangSpanish = 5;
inline constexpr int kLangItalian = 6;

inline constexpr int kLanguageOrder[6] = {
    kLangEnglish, kLangFrench, kLangGerman, kLangItalian, kLangSpanish, kLangJapanese};

inline constexpr bool ValidLanguage(int lang) {
  return lang == kLangEnglish || lang == kLangJapanese || lang == kLangGerman ||
         lang == kLangFrench || lang == kLangSpanish || lang == kLangItalian;
}

inline constexpr int NormalizeLanguage(int lang) {
  return ValidLanguage(lang) ? lang : kLangEnglish;
}

inline constexpr int LanguageIndex(int lang) {
  switch (lang) {
    case kLangFrench: return 1;
    case kLangGerman: return 2;
    case kLangItalian: return 3;
    case kLangSpanish: return 4;
    case kLangJapanese: return 5;
    case kLangEnglish:
    default: return 0;
  }
}

inline constexpr const char* LanguageNativeName(int lang) {
  switch (lang) {
    case kLangFrench: return "Français";
    case kLangGerman: return "Deutsch";
    case kLangItalian: return "Italiano";
    case kLangSpanish: return "Español";
    case kLangJapanese: return "日本語";
    case kLangEnglish:
    default: return "English";
  }
}

namespace l10n {

struct Strings {
  const char* title_main;
  const char* title_wizard;
  const char* close_word;
  const char* back;

  const char* grp_file;
  const char* grp_display;
  const char* grp_performance;
  const char* grp_controls;
  const char* grp_language;
  const char* grp_about;

  const char* restart;
  const char* pause;
  const char* resume;
  const char* quit_game;

  const char* fullscreen;
  const char* off;
  const char* on;
  const char* resolution;
  const char* applying_res;
  const char* fov_default;
  const char* fov_prefix;
  const char* fov_mark_default;
  const char* fov_mark_mid;
  const char* hd_textures;

  const char* frame_rate;
  const char* uncapped;
  const char* fps_note;
  const char* fps_counter;
  const char* vsync;
  const char* turbo_mode;
  const char* reciprocal_friendship;
  const char* reciprocal_note;
  const char* autosave;
  const char* autosave_note;

  const char* button_prompts;
  const char* prompt_auto;
  const char* prompt_keyboard;
  const char* configure_controls;
  const char* voice_language_label;
  const char* fmv_language_label;
  const char* voice_english;
  const char* voice_japanese;
  const char* language_label;

  const char* version_prefix;
  const char* unknown;
  const char* made_by;
  const char* check_updates;
  const char* footer_hint;

  const char* restart_title;
  const char* quit_title;
  const char* lang_restart_title;
  const char* fmv_extract_title;
  const char* fmv_extracting_title;
  const char* hd_download_title;
  const char* hd_downloading_title;
  const char* region_switch_title;
  const char* unsaved_lost;
  const char* lang_restart_body;
  const char* voice_restart_body;
  const char* fmv_extract_jp_body;
  const char* fmv_extract_en_body;
  const char* fmv_extracting_body;
  const char* hd_download_body;
  const char* hd_downloading_body;
  const char* region_switch_to_jp_body;
  const char* region_switch_to_en_body;
  const char* yes;
  const char* no;
  const char* switch_and_restart;
  const char* cancel;

  const char* wiz_keyboard;
  const char* wiz_press_input;
  const char* wiz_hint;
  const char* wiz_waiting;
  const char* wiz_deadzone_prefix;
  const char* wiz_camera_y;
  const char* wiz_camera_x;
  const char* wiz_cam_standard;
  const char* wiz_cam_reverse;
  const char* wiz_defaults;
  const char* wiz_save;

  const char* toast_capture_kb;
  const char* toast_capture_gp;
  const char* toast_save_err;
  const char* toast_saved_controls;
  const char* toast_cleared;
  const char* toast_defaults;
  const char* toast_cancelled;
  const char* toast_updated;
  const char* toast_restart_launcher;
  const char* toast_restart_err;
  const char* toast_lang_saved_no_launcher;
  const char* toast_voice_saved_no_launcher;
  const char* toast_update_launcher;
  const char* toast_update_err;
  const char* toast_update_checking;
  const char* toast_res_pending;
  const char* toast_save_fullscreen_err;
  const char* toast_save_fov_err;
  const char* toast_save_hd_err;
  const char* toast_save_fps_err;
  const char* toast_save_fps_counter_err;
  const char* toast_save_vsync_err;
  const char* toast_save_turbo_err;
  const char* toast_save_reciprocal_err;
  const char* toast_save_autosave_err;
  const char* toast_save_prompts_err;
  const char* toast_save_language_err;
  const char* toast_save_voice_err;
  const char* toast_save_fmv_err;
  const char* toast_jp_voices_missing;
  const char* toast_en_voices_missing;
  const char* toast_fmv_jp_iso_missing;
  const char* toast_fmv_usa_iso_missing;
  const char* toast_fmv_extract_ok;
  const char* toast_fmv_extract_err;
  const char* toast_hd_download_ok;
  const char* toast_hd_download_err;
  const char* toast_jp_game_missing;
  const char* toast_en_game_missing;

  const char* bind_unbound;
  const char* bind_button_unknown;
  const char* bind_axis_unknown;
  const char* bind_dpad_up;
  const char* bind_dpad_down;
  const char* bind_dpad_left;
  const char* bind_dpad_right;
  const char* bind_ls_x;
  const char* bind_ls_y;
  const char* bind_rs_x;
  const char* bind_rs_y;
  const char* bind_space;
  const char* bind_key_prefix;

  const char* tab_general;
  const char* tab_controls;
  const char* grp_gameplay;
  const char* tab_hint;
  const char* tab_hint_pad;
  const char* reset_defaults;
  const char* reset_defaults_title;
  const char* reset_defaults_body;
  const char* toast_reset_ok;
  const char* toast_reset_err;

  std::array<const char*, dwg2::input::Count> actions;
};

inline constexpr Strings kTables[6] = {
    // 0: English (1)
    {
        "Recomp Menu",
        "Controls Configuration",
        "Close",
        "Back",
        "File",
        "Display",
        "Performance",
        "Controls",
        "Language",
        "About",
        "Restart",
        "Pause",
        "Resume",
        "Quit Game",
        "Fullscreen",
        "Off",
        "On",
        "Resolution",
        "Applying resolution...",
        "FOV: Default",
        "FOV: +",
        "Default",
        "+50%",
        "HD 2D Textures",
        "Frame Rate",
        "Uncapped",
        "Above 60 FPS is experimental. Game logic stays at 60 Hz.",
        "FPS Counter",
        "VSync",
        "Turbo Mode (+10%)",
        "Reciprocal Friendship",
        "Mirrors gains and drops both ways (applies next mission).",
        "Autosave",
        "Saves automatically after missions (applies after Game Over too).",
        "Button Prompts",
        "Auto",
        "Keyboard",
        "Configure Controls",
        "Voice Language",
        "FMV Language",
        "English",
        "Japanese",
        "Language",
        "Version: ",
        "Unknown",
        "Made by Adeel",
        "Check for Updates",
        "D-Pad / Arrows: Navigate     A / Enter: Select     B / Esc: Close",
        "Restart Game?",
        "Quit Game?",
        "Restart Required",
        "FMV Extraction Required",
        "Extracting FMVs...",
        "Download HD 2D Textures?",
        "Downloading HD 2D Pack...",
        "Switch Game Version?",
        "Unsaved progress will be lost.",
        "Restart now to apply the new language? Unsaved progress will be lost.",
        "Restart now to apply the new voice language? Unsaved progress will be lost.",
        "Japanese FMVs require extracting ~3.0 GB from the JP ISO. Extract now?",
        "English FMVs require extracting ~2.7 GB from the USA ISO. Extract now?",
        "Please wait. The game is paused until finished.",
        "Recommended only above 720p (1440p/4K). Shared 2D art works on Japan; JP-only text stays native (~1.3 GB). Download?",
        "Please wait. The game is paused until finished.",
        "Switching to JP installs/launches Gundam Musou 2 (JP text, voices, FMVs). Save files are separate.",
        "This language installs/launches Dynasty Warriors: Gundam 2. Save files are separate.",
        "Yes",
        "No",
        "Switch & Restart",
        "Cancel",
        "Keyboard",
        "Press new input. Esc or B cancels.",
        "Bind: Click / Enter / A     Clear: Del / X     Scroll: Wheel / Arrows / D-Pad",
        "Waiting for input...",
        "Deadzone: ",
        "Up-Down Camera",
        "Left-Right Camera",
        "Standard",
        "Reverse",
        "Restore Defaults",
        "Save & Apply",
        "Press a key or combo (Esc cancels).",
        "Press a button, trigger or stick (Esc/Back cancels).",
        "Could not save settings.ini.",
        "Mappings saved and applied.",
        "Binding cleared. Save to apply.",
        "Defaults restored. Save to apply.",
        "Binding cancelled.",
        "Binding updated. Save to apply.",
        "Start via DWG2R.exe to use Restart.",
        "Restart could not be requested.",
        "Language saved. Restart via DWG2R.exe to apply.",
        "Voice language saved. Restart via DWG2R.exe to apply.",
        "Start via DWG2R.exe to check for updates.",
        "Update request could not be sent.",
        "Checking for updates...",
        "Resolution change pending.",
        "Could not save fullscreen setting.",
        "Could not save FOV setting.",
        "Could not save HD 2D texture setting.",
        "Could not save FPS setting.",
        "Could not save FPS counter.",
        "Could not save VSync setting.",
        "Could not save Turbo Mode.",
        "Could not save Reciprocal Friendship setting.",
        "Could not save Autosave setting.",
        "Could not save prompt style.",
        "Could not save language setting.",
        "Could not save voice language setting.",
        "Failed to save FMV language",
        "JP voices missing: JP ISO required",
        "EN voices missing: USA ISO required",
        "JP ISO required to extract JP FMVs",
        "USA ISO required to extract EN FMVs",
        "FMVs extracted. Restart required to apply.",
        "FMV extraction failed.",
        "HD 2D textures downloaded and enabled.",
        "HD 2D texture pack download failed.",
        "Japan ISO not found in game/ folder.",
        "USA/EU ISO not found in game/ folder.",
        "Unbound",
        "Button ?",
        "Axis ?",
        "D-Pad Up",
        "D-Pad Down",
        "D-Pad Left",
        "D-Pad Right",
        "Left Stick X",
        "Left Stick Y",
        "Right Stick X",
        "Right Stick Y",
        "Space",
        "Key ",
        "General",
        "Controls",
        "Gameplay",
        "Switch tabs with Tab or click",
        "Switch tabs: ",
        "Reset to Defaults",
        "Reset to Defaults?",
        "Restore graphics and gameplay defaults and use the disc's FMVs?",
        "Defaults restored.",
        "Could not restore all defaults.",
        {
            "A / Cross",        "B / Circle",       "X / Square",       "Y / Triangle",
            "LB / L1",          "RB / R1",          "LT / L2",          "RT / R2",
            "Back / Create",    "Start / Options",  "Left stick click", "Right stick click",
            "D-pad Up",         "D-pad Down",       "D-pad Left",       "D-pad Right",
            "Left stick Up",    "Left stick Down",  "Left stick Left",  "Left stick Right",
            "Right stick Up",   "Right stick Down", "Right stick Left", "Right stick Right",
            "Fullscreen",       "Recomp Menu",
        },
    },
    // 1: French (4)
    {
        "Menu Recomp",
        "Configuration des contrôles",
        "Fermer",
        "Retour",
        "Fichier",
        "Affichage",
        "Performance",
        "Contrôles",
        "Langue",
        "À propos",
        "Redémarrer",
        "Pause",
        "Reprendre",
        "Quitter le jeu",
        "Plein écran",
        "Désact.",
        "Activé",
        "Résolution",
        "Application...",
        "Champ : Défaut",
        "Champ : +",
        "Défaut",
        "+50%",
        "Textures 2D HD",
        "Fréquence d'images",
        "Illimité",
        "Au-delà de 60 FPS, expérimental. Logique de jeu à 60 Hz.",
        "Compteur FPS",
        "VSync",
        "Mode Turbo (+10%)",
        "Amitié réciproque",
        "Partage les gains et pertes dans les deux sens (prochaine mission).",
        "Sauvegarde auto",
        "Sauvegarde auto après les missions (y compris après Game Over).",
        "Icônes de boutons",
        "Auto",
        "Clavier",
        "Configurer les contrôles",
        "Langue des voix",
        "Langue des vidéos",
        "Anglais",
        "Japonais",
        "Langue",
        "Version : ",
        "Inconnue",
        "Créé par Adeel",
        "Rechercher des mises à jour",
        "Croix / Flèches : Naviguer     A / Entrée : Valider     B / Échap : Fermer",
        "Redémarrer le jeu ?",
        "Quitter le jeu ?",
        "Redémarrage requis",
        "Extraction vidéo requise",
        "Extraction des vidéos...",
        "Télécharger pack HD 2D ?",
        "Téléchargement pack HD 2D...",
        "Changer de version ?",
        "La progression non sauvegardée sera perdue.",
        "Redémarrer pour appliquer la langue ? Progrès non sauvé perdu.",
        "Redémarrer pour appliquer les voix ? Progrès non sauvé perdu.",
        "Les vidéos JP demandent ~3.0 Go extraits de l'ISO JP. Extraire ?",
        "Les vidéos EN demandent ~2.7 Go extraits de l'ISO USA. Extraire ?",
        "Veuillez patienter. Le jeu est en pause pendant l'opération.",
        "Recommandé au-delà de 720p (1440p/4K). L'art 2D commun fonctionne sur JP; le texte JP reste natif (~1.3 Go). Télécharger ?",
        "Veuillez patienter. Le jeu est en pause pendant l'opération.",
        "Passer en japonais installe/lance Gundam Musou 2 (textes, voix, vidéos JP). Sauvegardes séparées.",
        "Cette langue installe/lance Dynasty Warriors: Gundam 2. Sauvegardes séparées.",
        "Oui",
        "Non",
        "Changer et relancer",
        "Annuler",
        "Clavier",
        "Appuyez sur une touche. Échap ou B annule.",
        "Assigner : Clic / Entrée / A     Effacer : Suppr / X     Défiler : Molette / Flèches",
        "En attente...",
        "Zone morte : ",
        "Caméra haut-bas",
        "Caméra gauche-droite",
        "Normale",
        "Inversée",
        "Valeurs par défaut",
        "Enregistrer",
        "Appuyez sur une touche ou combinaison (Échap annule).",
        "Appuyez sur un bouton, gâchette ou stick (Échap/Back annule).",
        "Impossible d'enregistrer settings.ini.",
        "Touches enregistrées et appliquées.",
        "Touche effacée. Enregistrez pour appliquer.",
        "Défauts restaurés. Enregistrez pour appliquer.",
        "Assignation annulée.",
        "Touche mise à jour. Enregistrez pour appliquer.",
        "Lancez via DWG2R.exe pour redémarrer.",
        "Impossible de demander le redémarrage.",
        "Langue enregistrée. Relancez via DWG2R.exe.",
        "Langue des voix enregistrée. Relancez via DWG2R.exe.",
        "Lancez via DWG2R.exe pour les mises à jour.",
        "Impossible d'envoyer la demande de mise à jour.",
        "Recherche de mises à jour...",
        "Changement de résolution en cours.",
        "Impossible d'enregistrer le plein écran.",
        "Impossible d'enregistrer le champ de vision.",
        "Impossible d'enregistrer les textures HD 2D.",
        "Impossible d'enregistrer la fréquence FPS.",
        "Impossible d'enregistrer le compteur FPS.",
        "Impossible d'enregistrer la VSync.",
        "Impossible d'enregistrer le mode Turbo.",
        "Impossible d'enregistrer le paramètre d'amitié réciproque.",
        "Impossible d'enregistrer la sauvegarde auto.",
        "Impossible d'enregistrer le style d'icônes.",
        "Impossible d'enregistrer la langue.",
        "Impossible d'enregistrer la langue des voix.",
        "Impossible d'enregistrer la langue vidéo.",
        "Voix JP absentes : ISO JP requis",
        "Voix EN absentes : ISO USA requis",
        "ISO JP requis pour extraire les vidéos JP",
        "ISO USA requis pour extraire les vidéos EN",
        "Vidéos extraites. Redémarrage requis.",
        "Échec de l'extraction vidéo.",
        "Textures HD 2D téléchargées et activées.",
        "Échec du téléchargement des textures HD 2D.",
        "ISO japonais introuvable dans game/.",
        "ISO USA/EU introuvable dans game/.",
        "Non assigné",
        "Bouton ?",
        "Axe ?",
        "Croix Haut",
        "Croix Bas",
        "Croix Gauche",
        "Croix Droite",
        "Stick gauche X",
        "Stick gauche Y",
        "Stick droit X",
        "Stick droit Y",
        "Espace",
        "Touche ",
        "Général",
        "Commandes",
        "Jeu",
        "Onglets : Tab ou clic",
        "Onglets : ",
        "Rétablir les paramètres par défaut",
        "Rétablir les paramètres par défaut ?",
        "Rétablir les réglages graphiques et de jeu et utiliser les vidéos du disque ?",
        "Paramètres par défaut rétablis.",
        "Impossible de rétablir tous les paramètres.",
        {
            "A / Croix",         "B / Cercle",        "X / Carré",         "Y / Triangle",
            "LB / L1",           "RB / R1",           "LT / L2",           "RT / R2",
            "Back / Create",     "Start / Options",   "Clic stick gauche", "Clic stick droit",
            "Croix Haut",        "Croix Bas",         "Croix Gauche",      "Croix Droite",
            "Stick gauche Haut", "Stick gauche Bas",  "Stick gauche Gauche","Stick gauche Droite",
            "Stick droit Haut",  "Stick droit Bas",   "Stick droit Gauche","Stick droit Droite",
            "Plein écran",       "Menu Recomp",
        },
    },
    // 2: German (3)
    {
        "Recomp-Menü",
        "Steuerungskonfiguration",
        "Schließen",
        "Zurück",
        "Datei",
        "Anzeige",
        "Leistung",
        "Steuerung",
        "Sprache",
        "Info",
        "Neustart",
        "Pause",
        "Fortsetzen",
        "Spiel beenden",
        "Vollbild",
        "Aus",
        "Ein",
        "Auflösung",
        "Wird angewendet...",
        "Sichtfeld: Std.",
        "Sichtfeld: +",
        "Standard",
        "+50%",
        "HD-2D-Texturen",
        "Bildrate",
        "Unbegrenzt",
        "Über 60 FPS ist experimentell. Spiellogik bleibt bei 60 Hz.",
        "FPS-Zähler",
        "VSync",
        "Turbo-Modus (+10%)",
        "Gegenseitige Freundschaft",
        "Spiegelt Gewinne und Verluste beidseitig (ab nächster Mission).",
        "Autom. Speichern",
        "Speichert nach Missionen automatisch (gilt auch nach Game Over).",
        "Tastensymbole",
        "Auto",
        "Tastatur",
        "Steuerung anpassen",
        "Sprachausgabe",
        "Videosprache",
        "Englisch",
        "Japanisch",
        "Sprache",
        "Version: ",
        "Unbekannt",
        "Erstellt von Adeel",
        "Nach Updates suchen",
        "Steuerkreuz / Pfeile: Wählen     A / Enter: Bestätigen     B / Esc: Schließen",
        "Spiel neu starten?",
        "Spiel beenden?",
        "Neustart erforderlich",
        "Video-Extraktion erforderlich",
        "Extrahiere Videos...",
        "HD-2D-Paket laden?",
        "Lade HD-2D-Paket...",
        "Spielversion wechseln?",
        "Nicht gespeicherter Fortschritt geht verloren.",
        "Zum Übernehmen neu starten? Ungespeichertes geht verloren.",
        "Zum Übernehmen neu starten? Ungespeichertes geht verloren.",
        "JP-Videos extrahieren ~3.0 GB aus der JP-ISO. Jetzt extrahieren?",
        "EN-Videos extrahieren ~2.7 GB aus der USA-ISO. Jetzt extrahieren?",
        "Bitte warten. Das Spiel ist bis zum Abschluss pausiert.",
        "Nur über 720p empfohlen (1440p/4K). Geteilte 2D-Grafik läuft auf JP; rein japanischer Text bleibt nativ (~1.3 GB). Laden?",
        "Bitte warten. Das Spiel ist bis zum Abschluss pausiert.",
        "Japanisch installiert/startet Gundam Musou 2 (JP-Text/Ton/Videos). Eigene Speicherstände.",
        "Diese Sprache installiert/startet Dynasty Warriors: Gundam 2. Eigene Speicherstände.",
        "Ja",
        "Nein",
        "Wechseln & Neu starten",
        "Abbrechen",
        "Tastatur",
        "Neue Taste drücken. Esc oder B bricht ab.",
        "Belegen: Klick / Enter / A     Löschen: Entf / X     Scrollen: Rad / Pfeile",
        "Warte auf Eingabe...",
        "Totzone: ",
        "Kamera Oben/Unten",
        "Kamera Links/Rechts",
        "Standard",
        "Umgekehrt",
        "Standardwerte",
        "Speichern",
        "Taste oder Kombination drücken (Esc bricht ab).",
        "Taste, Trigger oder Stick drücken (Esc/Back bricht ab).",
        "settings.ini konnte nicht gespeichert werden.",
        "Belegung gespeichert und angewendet.",
        "Belegung gelöscht. Zum Übernehmen speichern.",
        "Standard wiederhergestellt. Zum Übernehmen speichern.",
        "Belegung abgebrochen.",
        "Belegung aktualisiert. Zum Übernehmen speichern.",
        "Für Neustart über DWG2R.exe starten.",
        "Neustart konnte nicht angefordert werden.",
        "Sprache gespeichert. Über DWG2R.exe neu starten.",
        "Sprachausgabe gespeichert. Über DWG2R.exe neu starten.",
        "Für Updates über DWG2R.exe starten.",
        "Update-Anfrage fehlgeschlagen.",
        "Suche nach Updates...",
        "Auflösungswechsel läuft noch.",
        "Vollbild konnte nicht gespeichert werden.",
        "Sichtfeld konnte nicht gespeichert werden.",
        "HD-2D-Texturen konnten nicht gespeichert werden.",
        "FPS-Limit konnte nicht gespeichert werden.",
        "FPS-Zähler konnte nicht gespeichert werden.",
        "VSync konnte nicht gespeichert werden.",
        "Turbo-Modus konnte nicht gespeichert werden.",
        "Einstellung für gegenseitige Freundschaft nicht gespeichert.",
        "Autosave-Einstellung konnte nicht gespeichert werden.",
        "Symbolstil konnte nicht gespeichert werden.",
        "Sprache konnte nicht gespeichert werden.",
        "Sprachausgabe konnte nicht gespeichert werden.",
        "Videosprache konnte nicht gespeichert werden.",
        "JP-Stimmen fehlen: JP-ISO erforderlich",
        "EN-Stimmen fehlen: USA-ISO erforderlich",
        "JP-ISO für JP-Videos erforderlich",
        "USA-ISO für EN-Videos erforderlich",
        "Videos extrahiert. Neustart erforderlich.",
        "Video-Extraktion fehlgeschlagen.",
        "HD-2D-Texturen geladen und aktiviert.",
        "Download des HD-2D-Pakets fehlgeschlagen.",
        "Japan-ISO nicht im Ordner game/ gefunden.",
        "USA/EU-ISO nicht im Ordner game/ gefunden.",
        "Nicht belegt",
        "Taste ?",
        "Achse ?",
        "Steuerkreuz Hoch",
        "Steuerkreuz Runter",
        "Steuerkreuz Links",
        "Steuerkreuz Rechts",
        "Linker Stick X",
        "Linker Stick Y",
        "Rechter Stick X",
        "Rechter Stick Y",
        "Leertaste",
        "Taste ",
        "Allgemein",
        "Steuerung",
        "Spiel",
        "Reiter: Tab oder Klick",
        "Reiter: ",
        "Standards wiederherstellen",
        "Standards wiederherstellen?",
        "Grafik und Spiel zurücksetzen und Videos von der Disc verwenden?",
        "Standards wiederhergestellt.",
        "Nicht alle Standards konnten wiederhergestellt werden.",
        {
            "A / Kreuz",          "B / Kreis",          "X / Viereck",        "Y / Dreieck",
            "LB / L1",            "RB / R1",            "LT / L2",            "RT / R2",
            "Back / Create",      "Start / Options",    "Linker Stick-Klick", "Rechter Stick-Klick",
            "Steuerkreuz Hoch",   "Steuerkreuz Runter", "Steuerkreuz Links",  "Steuerkreuz Rechts",
            "Linker Stick Hoch",  "Linker Stick Runter","Linker Stick Links", "Linker Stick Rechts",
            "Rechter Stick Hoch", "Rechter Stick Runter","Rechter Stick Links","Rechter Stick Rechts",
            "Vollbild",           "Recomp-Menü",
        },
    },
    // 3: Italian (6)
    {
        "Menu Recomp",
        "Configurazione comandi",
        "Chiudi",
        "Indietro",
        "File",
        "Schermo",
        "Prestazioni",
        "Comandi",
        "Lingua",
        "Info",
        "Riavvia",
        "Pausa",
        "Riprendi",
        "Esci dal gioco",
        "Schermo intero",
        "Disatt.",
        "Attivo",
        "Risoluzione",
        "Applicazione...",
        "FOV: Predef.",
        "FOV: +",
        "Predef.",
        "+50%",
        "Texture 2D HD",
        "Frequenza fotogrammi",
        "Illimitato",
        "Oltre 60 FPS è sperimentale. La logica resta a 60 Hz.",
        "Contatore FPS",
        "VSync",
        "Modalità Turbo (+10%)",
        "Amicizia reciproca",
        "Condivide guadagni e cali in entrambi i sensi (proxima missione).",
        "Salvataggio auto",
        "Salva in automatico dopo le missioni (vale anche dopo Game Over).",
        "Icone pulsanti",
        "Auto",
        "Tastiera",
        "Configura comandi",
        "Lingua voci",
        "Lingua filmati",
        "Inglese",
        "Giapponese",
        "Lingua",
        "Versione: ",
        "Sconosciuta",
        "Creato da Adeel",
        "Cerca aggiornamenti",
        "Croce / Frecce: Naviga     A / Invio: Seleziona     B / Esc: Chiudi",
        "Riavviare il gioco?",
        "Uscire dal gioco?",
        "Riavvio richiesto",
        "Estrazione filmati richiesta",
        "Estrazione filmati...",
        "Scaricare pacchetto HD 2D?",
        "Download pacchetto HD 2D...",
        "Cambiare versione?",
        "I progressi non salvati andranno persi.",
        "Riavviare per applicare la lingua? I dati non salvati si perdono.",
        "Riavviare per applicare le voci? I dati non salvati si perdono.",
        "I filmati JP richiedono ~3.0 GB estratti dall'ISO JP. Estrarre?",
        "I filmati EN richiedono ~2.7 GB estratti dall'ISO USA. Estrarre?",
        "Attendere. Il gioco è in pausa fino al termine.",
        "Consigliato solo oltre 720p (1440p/4K). L'arte 2D condivisa funziona su JP; il testo JP resta nativo (~1.3 GB). Scaricare?",
        "Attendere. Il gioco è in pausa fino al termine.",
        "Il giapponese installa/avvia Gundam Musou 2 (testo/voci/video JP). Salvataggi separati.",
        "Questa lingua installa/avvia Dynasty Warriors: Gundam 2. I salvataggi sono separati.",
        "Sì",
        "No",
        "Cambia e riavvia",
        "Annulla",
        "Tastiera",
        "Premi un comando. Esc o B annulla.",
        "Assegna: Clic / Invio / A     Cancella: Canc / X     Scorri: Rotella / Frecce",
        "In attesa...",
        "Zona morta: ",
        "Visuale Su/Giù",
        "Visuale Sinistra/Destra",
        "Standard",
        "Invertita",
        "Predefiniti",
        "Salva e applica",
        "Premi un tasto o combinazione (Esc annulla).",
        "Premi un pulsante, grilletto o levetta (Esc/Back annulla).",
        "Impossibile salvare settings.ini.",
        "Comandi salvati e applicati.",
        "Comando rimosso. Salva per applicare.",
        "Predefiniti ripristinati. Salva per applicare.",
        "Assegnazione annullata.",
        "Comando aggiornato. Salva per applicare.",
        "Avvia da DWG2R.exe per riavviare.",
        "Impossibile richiedere il riavvio.",
        "Lingua salvata. Riavvia da DWG2R.exe.",
        "Lingua voci salvata. Riavvia da DWG2R.exe.",
        "Avvia da DWG2R.exe per gli aggiornamenti.",
        "Richiesta aggiornamento non inviata.",
        "Ricerca aggiornamenti...",
        "Cambio risoluzione in corso.",
        "Impossibile salvare schermo intero.",
        "Impossibile salvare il FOV.",
        "Impossibile salvare le texture HD 2D.",
        "Impossibile salvare gli FPS.",
        "Impossibile salvare il contatore FPS.",
        "Impossibile salvare VSync.",
        "Impossibile salvare modalità Turbo.",
        "Impossibile salvare l'impostazione Amicizia reciproca.",
        "Impossibile salvare l'impostazione di salvataggio auto.",
        "Impossibile salvare stile pulsanti.",
        "Impossibile salvare la lingua.",
        "Impossibile salvare la lingua voci.",
        "Impossibile salvare la lingua filmati.",
        "Voci JP assenti: ISO JP richiesto",
        "Voci EN assenti: ISO USA richiesto",
        "ISO JP richiesto per estrarre filmati JP",
        "ISO USA richiesto per estrarre filmati EN",
        "Filmati estratti. Riavvio richiesto.",
        "Estrazione filmati non riuscita.",
        "Texture HD 2D scaricate e attivate.",
        "Download delle texture HD 2D non riuscito.",
        "ISO giapponese non trovato in game/.",
        "ISO USA/EU non trovato in game/.",
        "Non assegnato",
        "Pulsante ?",
        "Asse ?",
        "Croce Su",
        "Croce Giù",
        "Croce Sinistra",
        "Croce Destra",
        "Levetta sin. X",
        "Levetta sin. Y",
        "Levetta des. X",
        "Levetta des. Y",
        "Spazio",
        "Tasto ",
        "Generali",
        "Comandi",
        "Gioco",
        "Schede: Tab o clic",
        "Schede: ",
        "Ripristina predefiniti",
        "Ripristinare le impostazioni predefinite?",
        "Ripristinare le impostazioni grafiche e di gioco e usare i filmati del disco?",
        "Impostazioni predefinite ripristinate.",
        "Impossibile ripristinare tutte le impostazioni.",
        {
            "A / Croce",          "B / Cerchio",        "X / Quadrato",       "Y / Triangolo",
            "LB / L1",            "RB / R1",            "LT / L2",            "RT / R2",
            "Back / Create",      "Start / Options",    "Clic levetta sin.",  "Clic levetta des.",
            "Croce Su",           "Croce Giù",          "Croce Sinistra",     "Croce Destra",
            "Levetta sin. Su",    "Levetta sin. Giù",   "Levetta sin. SX",    "Levetta sin. DX",
            "Levetta des. Su",    "Levetta des. Giù",   "Levetta des. SX",    "Levetta des. DX",
            "Schermo intero",     "Menu Recomp",
        },
    },
    // 4: Spanish (5)
    {
        "Menú Recomp",
        "Configuración de controles",
        "Cerrar",
        "Volver",
        "Archivo",
        "Pantalla",
        "Rendimiento",
        "Controles",
        "Idioma",
        "Acerca de",
        "Reiniciar",
        "Pausa",
        "Reanudar",
        "Salir del juego",
        "Pantalla completa",
        "No",
        "Sí",
        "Resolución",
        "Aplicando...",
        "FOV: Predet.",
        "FOV: +",
        "Predet.",
        "+50%",
        "Texturas 2D HD",
        "Frecuencia de imagen",
        "Sin límite",
        "Más de 60 FPS es experimental. La lógica sigue a 60 Hz.",
        "Contador de FPS",
        "VSync",
        "Modo Turbo (+10%)",
        "Amistad recíproca",
        "Refleja subidas y bajadas en ambos sentidos (próxima misión).",
        "Autoguardado",
        "Guarda automáticamente tras misiones (también tras Game Over).",
        "Iconos de botones",
        "Auto",
        "Teclado",
        "Configurar controles",
        "Idioma de voces",
        "Idioma de videos",
        "Inglés",
        "Japonés",
        "Idioma",
        "Versión: ",
        "Desconocida",
        "Hecho por Adeel",
        "Buscar actualizaciones",
        "Cruceta / Flechas: Navegar     A / Enter: Elegir     B / Esc: Cerrar",
        "¿Reiniciar el juego?",
        "¿Salir del juego?",
        "Reinicio necesario",
        "Extracción de videos",
        "Extrayendo videos...",
        "¿Descargar paquete HD 2D?",
        "Descargando paquete HD 2D...",
        "¿Cambiar de versión?",
        "Se perderá el progreso no guardado.",
        "¿Reiniciar para aplicar el idioma? Se perderá lo no guardado.",
        "¿Reiniciar para aplicar las voces? Se perderá lo no guardado.",
        "Los videos JP extraen ~3.0 GB del ISO JP. ¿Extraer ahora?",
        "Los videos EN extraen ~2.7 GB del ISO USA. ¿Extraer ahora?",
        "Espera. El juego está en pausa hasta terminar.",
        "Recomendado solo sobre 720p (1440p/4K). Arte 2D común en Japón; el texto JP sigue nativo (~1.3 GB). ¿Descargar?",
        "Espera. El juego está en pausa hasta terminar.",
        "El japonés instala/inicia Gundam Musou 2 (texto/voz/video JP). Partidas separadas.",
        "Este idioma instala/inicia Dynasty Warriors: Gundam 2. Las partidas guardadas van aparte.",
        "Sí",
        "No",
        "Cambiar y reiniciar",
        "Cancelar",
        "Teclado",
        "Pulsa una entrada. Esc o B cancela.",
        "Asignar: Clic / Enter / A     Borrar: Supr / X     Desplazar: Rueda / Flechas",
        "Esperando entrada...",
        "Zona muerta: ",
        "Cámara arriba/abajo",
        "Cámara izq./der.",
        "Estándar",
        "Invertida",
        "Restaurar",
        "Guardar",
        "Pulsa una tecla o combinación (Esc cancela).",
        "Pulsa un botón, gatillo o stick (Esc/Back cancela).",
        "No se pudo guardar settings.ini.",
        "Controles guardados y aplicados.",
        "Asignación borrada. Guarda para aplicar.",
        "Valores restaurados. Guarda para aplicar.",
        "Asignación cancelada.",
        "Asignación actualizada. Guarda para aplicar.",
        "Inicia con DWG2R.exe para reiniciar.",
        "No se pudo solicitar el reinicio.",
        "Idioma guardado. Reinicia con DWG2R.exe.",
        "Idioma de voces guardado. Reinicia con DWG2R.exe.",
        "Inicia con DWG2R.exe para buscar actualizaciones.",
        "No se pudo enviar la solicitud.",
        "Buscando actualizaciones...",
        "Cambio de resolución pendiente.",
        "No se pudo guardar pantalla completa.",
        "No se pudo guardar el FOV.",
        "No se pudieron guardar las texturas HD 2D.",
        "No se pudieron guardar los FPS.",
        "No se pudo guardar contador FPS.",
        "No se pudo guardar VSync.",
        "No se pudo guardar modo Turbo.",
        "No se pudo guardar la opción de Amistad recíproca.",
        "No se pudo guardar la opción de autoguardado.",
        "No se pudo guardar estilo de iconos.",
        "No se pudo guardar el idioma.",
        "No se pudo guardar el idioma de voces.",
        "No se pudo guardar el idioma de videos.",
        "Faltan voces JP: requiere ISO JP",
        "Faltan voces EN: requiere ISO USA",
        "ISO JP necesario para extraer videos JP",
        "ISO USA necesario para extraer videos EN",
        "Videos extraídos. Reinicio necesario.",
        "Error al extraer los videos.",
        "Texturas HD 2D descargadas y activadas.",
        "Error al descargar las texturas HD 2D.",
        "ISO japonés no encontrado en game/.",
        "ISO USA/EU no encontrado en game/.",
        "Sin asignar",
        "Botón ?",
        "Eje ?",
        "Cruceta Arriba",
        "Cruceta Abajo",
        "Cruceta Izquierda",
        "Cruceta Derecha",
        "Stick izq. X",
        "Stick izq. Y",
        "Stick der. X",
        "Stick der. Y",
        "Espacio",
        "Tecla ",
        "General",
        "Controles",
        "Juego",
        "Pestañas: Tab o clic",
        "Pestañas: ",
        "Restablecer valores",
        "¿Restablecer los valores predeterminados?",
        "¿Restablecer los ajustes gráficos y de juego y usar los vídeos del disco?",
        "Valores predeterminados restablecidos.",
        "No se pudieron restablecer todos los valores.",
        {
            "A / Cruz",           "B / Círculo",        "X / Cuadrado",       "Y / Triángulo",
            "LB / L1",            "RB / R1",            "LT / L2",            "RT / R2",
            "Back / Create",      "Start / Options",    "Clic stick izq.",    "Clic stick der.",
            "Cruceta Arriba",     "Cruceta Abajo",      "Cruceta Izq.",       "Cruceta Der.",
            "Stick izq. Arriba",  "Stick izq. Abajo",   "Stick izq. Izq.",    "Stick izq. Der.",
            "Stick der. Arriba",  "Stick der. Abajo",   "Stick der. Izq.",    "Stick der. Der.",
            "Pantalla completa",  "Menú Recomp",
        },
    },
    // 5: Japanese (2)
    {
        "リコンプメニュー",
        "コントロール設定",
        "閉じる",
        "戻る",
        "ファイル",
        "画面",
        "性能",
        "操作",
        "言語",
        "情報",
        "再起動",
        "一時停止",
        "再開",
        "ゲーム終了",
        "フルスクリーン",
        "OFF",
        "ON",
        "解像度",
        "適用中...",
        "視野角: 標準",
        "視野角: +",
        "標準",
        "+50%",
        "HD 2Dテクスチャ",
        "フレームレート",
        "無制限",
        "60 FPS超は実験的です。ゲーム進行は60 Hzで動作します。",
        "FPS表示",
        "垂直同期",
        "ターボモード (+10%)",
        "双方向の友好度",
        "次のミッションから適用されます。",
        "オートセーブ",
        "ミッション終了時に自動保存（ゲームオーバー時にも適用）。",
        "ボタン表示",
        "自動",
        "キーボード",
        "操作設定を開く",
        "音声言語",
        "ムービー言語",
        "英語",
        "日本語",
        "言語",
        "バージョン: ",
        "不明",
        "制作: Adeel",
        "アップデート確認",
        "十字キー / 方向キー: 選択     A / Enter: 決定     B / Esc: 閉じる",
        "再起動しますか？",
        "終了しますか？",
        "再起動が必要です",
        "ムービー展開が必要です",
        "ムービーを展開中...",
        "HD 2Dダウンロード？",
        "HD 2Dパックをダウンロード中...",
        "ゲームを切り替えますか？",
        "未保存のデータは失われます。",
        "新しい言語を適用するため再起動しますか？未保存のデータは失われます。",
        "新しい音声言語を適用するため再起動しますか？未保存のデータは失われます。",
        "日本語ムービーにはJP ISOから約3.0 GBの展開が必要です。展開しますか？",
        "英語ムービーにはUSA ISOから約2.7 GBの展開が必要です。展開しますか？",
        "しばらくお待ちください。完了までゲームは一時停止します。",
        "720p超（1440p/4K）でのみおすすめ。同じ2DアートはJPでも動作し、日本語だけのテキストはそのままです（約1.3 GB）。ダウンロード？",
        "しばらくお待ちください。完了までゲームは一時停止します。",
        "「ガンダム無双2」をインストールして起動。日本語テキスト・音声・ムービーで動作します。セーブデータは別管理です。",
        "この言語へ切替で「Dynasty Warriors: Gundam 2」をインストール／起動します。セーブデータは別管理です。",
        "はい",
        "いいえ",
        "切替して再起動",
        "キャンセル",
        "キーボード",
        "新しい入力を押してください。EscまたはBで取消。",
        "設定: クリック / Enter / A     解除: Del / X     移動: ホイール / 十字キー",
        "入力待ち...",
        "デッドゾーン: ",
        "カメラ上下",
        "カメラ左右",
        "標準",
        "リバース",
        "初期設定に戻す",
        "保存して適用",
        "キーまたは組み合わせを押してください (Escで取消)。",
        "ボタン・トリガー・スティックを入力 (Esc/Backで取消)。",
        "settings.iniを保存できませんでした。",
        "操作設定を保存して適用しました。",
        "割り当てを解除しました。保存して適用してください。",
        "初期設定に戻しました。保存して適用してください。",
        "割り当てをキャンセルしました。",
        "割り当てを更新しました。保存して適用してください。",
        "再起動を使うにはDWG2R.exeから起動してください。",
        "再起動を要求できませんでした。",
        "言語を保存しました。DWG2R.exeから再起動してください。",
        "音声言語を保存しました。DWG2R.exeから再起動してください。",
        "更新確認にはDWG2R.exeから起動してください。",
        "更新確認を送信できませんでした。",
        "アップデートを確認中...",
        "解像度を変更中です。",
        "フルスクリーン設定を保存できませんでした。",
        "視野角設定を保存できませんでした。",
        "HD 2Dテクスチャ設定を保存できませんでした。",
        "FPS設定を保存できませんでした。",
        "FPS表示設定を保存できませんでした。",
        "垂直同期設定を保存できませんでした。",
        "ターボモードを保存できませんでした。",
        "双方向の友好度の設定を保存できませんでした。",
        "オートセーブ設定を保存できませんでした。",
        "ボタン表示設定を保存できませんでした。",
        "言語設定を保存できませんでした。",
        "音声言語設定を保存できませんでした。",
        "ムービー言語設定を保存できませんでした。",
        "日本語音声がありません: JP ISOが必要です",
        "英語音声がありません: USA ISOが必要です",
        "日本語ムービー展開にはJP ISOが必要です",
        "英語ムービー展開にはUSA ISOが必要です",
        "ムービー展開完了。適用するには再起動が必要です。",
        "ムービーの展開に失敗しました。",
        "HD 2Dテクスチャのダウンロードが完了しました。",
        "HD 2Dテクスチャのダウンロードに失敗しました。",
        "game/フォルダにJP ISOが見つかりません。",
        "game/フォルダにUSA/EU ISOが見つかりません。",
        "未設定",
        "ボタン ?",
        "アナログ ?",
        "十字キー上",
        "十字キー下",
        "十字キー左",
        "十字キー右",
        "左スティック X",
        "左スティック Y",
        "右スティック X",
        "右スティック Y",
        "スペース",
        "キー ",
        "ゲーム設定",
        "操作設定",
        "ゲーム",
        "タブ選択: Tab / クリック",
        "タブ選択: ",
        "初期設定に戻す",
        "初期設定に戻しますか？",
        "画面とゲームを標準設定に戻し、ディスクのムービーを使います。",
        "設定を標準に戻しました。",
        "設定を標準に戻せませんでした。",
        {
            "A / ×",            "B / ○",            "X / □",            "Y / △",
            "LB / L1",          "RB / R1",          "LT / L2",          "RT / R2",
            "Back / Create",    "Start / Options",  "左スティック押込",  "右スティック押込",
            "十字キー上",        "十字キー下",        "十字キー左",        "十字キー右",
            "左スティック上",    "左スティック下",    "左スティック左",    "左スティック右",
            "右スティック上",    "右スティック下",    "右スティック左",    "右スティック右",
            "フルスクリーン",    "リコンプメニュー",
        },
    },
};

inline const Strings& Get(int lang) { return kTables[LanguageIndex(lang)]; }

inline const char* VoiceLanguageName(int lang, int voice_lang) {
  const auto& s = Get(lang);
  return voice_lang == 1 ? s.voice_japanese : s.voice_english;
}

inline std::string PromptStyleLabel(int lang, int style) {
  const auto& s = Get(lang);
  if (style == dwg2::prompts::kAuto) return s.prompt_auto;
  if (style == dwg2::prompts::kKeyboard) return s.prompt_keyboard;
  return dwg2::prompts::StyleName(style);
}

inline std::string FormatTabs(int lang, int style) {
  const auto& s = Get(lang);
  if (style == dwg2::prompts::kKeyboard) return s.tab_hint;
  const char* keys = dwg2::prompts::IsPlayStation(style) ? "L1 / R1" :
                     style == dwg2::prompts::kSwitch ? "L / R" : "LB / RB";
  return std::string(s.tab_hint_pad) + keys;
}

inline std::string FormatClose(int lang, int prompt_style) {
  const char* btn = dwg2::prompts::IsPlayStation(prompt_style)
                        ? "L2  "
                        : (prompt_style == dwg2::prompts::kKeyboard
                               ? "F1  "
                               : (prompt_style == dwg2::prompts::kSwitch ? "ZL  " : "LT  "));
  return std::string(btn) + Get(lang).close_word;
}

inline std::string FormatFov(int lang, int fov) {
  const auto& s = Get(lang);
  return fov == 0 ? std::string(s.fov_default) : std::string(s.fov_prefix) + std::to_string(fov) + "%";
}

inline std::string FormatDeadzone(int lang, int dz) {
  return std::string(Get(lang).wiz_deadzone_prefix) + std::to_string(dz) + "%";
}

inline std::string FormatVersion(int lang, std::string_view ver) {
  const auto& s = Get(lang);
  return std::string(s.version_prefix) + (ver.empty() ? std::string(s.unknown) : std::string(ver));
}

}  // namespace l10n
}  // namespace dwg2::recomp_menu
