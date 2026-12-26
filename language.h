#pragma once
#include <string>

// Built into the executable. Only the UI thread changes the language.
namespace i18n {
inline bool english=false;
struct Text {
    const wchar_t *de, *en;
    const wchar_t *operator()() const { return english ? en : de; }
};

inline constexpr Text office{L"Büro", L"Office"};
inline constexpr Text lounge{L"Wohnzimmer", L"Living room"};
inline constexpr Text options{L"Optionen", L"Options"};
inline constexpr Text gather{L"Fenster auf Primäranzeige verschieben", L"Move windows to primary display"};
inline constexpr Text minimize{L"Minimieren", L"Minimize"};
inline constexpr Text close{L"Schließen", L"Close"};
inline constexpr Text windowsSound{L"Windows-Sound", L"Windows Sound"};
inline constexpr Text dismiss{L"Hinweis schließen", L"Dismiss message"};
inline constexpr Text whenSwitching{L"Beim Profilwechsel", L"When switching profiles"};
inline constexpr Text move{L"Fenster mitnehmen", L"Move windows"};
inline constexpr Text changeAudio{L"Audioausgang wechseln", L"Switch audio output"};
inline constexpr Text startup{L"Mit Windows starten", L"Start with Windows"};
inline constexpr Text language{L"Sprache", L"Language"};
inline constexpr Text assign{L"Geräte zuordnen", L"Assign devices"};
inline constexpr Text reload{L"Aktualisieren", L"Refresh"};
inline constexpr Text unassigned{L"Nicht zugeordnet", L"Not assigned"};
inline constexpr Text noAudioChange{L"Unverändert lassen", L"Keep current output"};
inline constexpr Text uniqueDisplay{L"Bitte für jedes Profil einen anderen Monitor wählen.", L"Choose a different display for each profile."};
inline constexpr Text setupHint{L"Speichern ändert nur die Zuordnung. Der Wechsel erfolgt über das Profil.", L"Saving only assigns devices. Select a profile to switch."};
inline constexpr Text audioOff{L"„Audioausgang wechseln“ ist unter Optionen ausgeschaltet.", L"“Switch audio output” is turned off in Options."};
inline constexpr Text open{L"ScreenShift öffnen", L"Open ScreenShift"};
inline constexpr Text quit{L"Schließen", L"Close"};
inline constexpr Text rename{L"Profil bearbeiten", L"Edit profile"};
inline constexpr Text position{L"Fensterposition", L"Window position"};
inline constexpr Text centered{L"Zentriert", L"Centered"};
inline constexpr Text lowerRight{L"Unten rechts", L"Bottom right"};
inline constexpr Text general{L"Allgemein", L"General"};
inline constexpr Text remember{L"Fensterpositionen merken", L"Remember window positions"};
inline constexpr Text center{L"Mauszeiger zentrieren", L"Center mouse pointer"};
inline constexpr Text trayStart{L"Minimiert im Tray starten", L"Start minimized to tray"};
inline constexpr Text screen{L"Anzeige", L"Display"};
inline constexpr Text resolution{L"Auflösung", L"Resolution"};
inline constexpr Text frequency{L"Bildwiederholfrequenz", L"Refresh rate"};
inline constexpr Text keep{L"Beibehalten", L"Keep current"};
inline constexpr Text off{L"Aus", L"Off"};
inline constexpr Text on{L"Ein", L"On"};
inline constexpr Text output{L"Soundausgang", L"Audio output"};
inline constexpr Text badMode{L"Auflösung und Hz sind in dieser Kombination nicht verfügbar. Bitte Profil prüfen.", L"This resolution and refresh rate combination is unavailable. Check your profile."};
inline constexpr Text mouseFailed{L"Mauszeiger konnte nicht zentriert werden.", L"Could not center the pointer."};
inline constexpr Text profileName{L"Profilname", L"Profile name"};
inline constexpr Text cancel{L"Abbrechen", L"Cancel"};
inline constexpr Text save{L"Speichern", L"Save"};
inline constexpr Text active{L"✓   Aktiv", L"✓   Active"};
inline constexpr Text profileActive{L"Profil aktiv", L"Active profile"};
inline constexpr Text profileInactive{L"Profil inaktiv", L"Inactive profile"};
inline constexpr Text duplicate{L"Dupliziert", L"Duplicated"};
inline constexpr Text primary{L"Primäranzeige", L"Primary display"};
inline constexpr Text secondary{L"Sekundäranzeige", L"Secondary display"};
inline constexpr Text syncUnknown{L"G-Sync/FreeSync unbekannt", L"G-Sync/FreeSync unknown"};
inline constexpr Text gamingOn{L"FreeSync für Spiele eingeschaltet", L"FreeSync enabled for games"};
inline constexpr Text gamingOff{L"FreeSync für Spiele ausgeschaltet", L"FreeSync disabled for games"};
inline constexpr Text syncOn{L"G-Sync/FreeSync aktiv", L"G-Sync/FreeSync active"};
inline constexpr Text syncOff{L"G-Sync/FreeSync inaktiv", L"G-Sync/FreeSync inactive"};
inline constexpr Text hdrLocked{L"Windows HDR gesperrt", L"Windows HDR locked"};
inline constexpr Text hdrUnsupported{L"HDR nicht unterstützt", L"HDR not supported"};
inline constexpr Text hdrInactive{L"Windows HDR (inaktiv)", L"Windows HDR (inactive)"};
inline constexpr Text disconnected{L"Nicht verbunden", L"Not connected"};
inline constexpr Text extend{L"Desktop erweitern", L"Extend desktop"};
inline constexpr Text reapply{L"Profil erneut anwenden", L"Reapply profile"};
inline constexpr Text noTray{L"Kein Infobereich verfügbar. X beendet die App.", L"System tray unavailable. Closing the window will exit the app."};
inline constexpr Text verificationFailed{L"Vorgang konnte nicht überprüft werden.", L"Could not verify the change."};
inline constexpr Text soundFailed{L"Audioänderung nicht bestätigt. Bitte „Windows-Sound“ prüfen.", L"Could not confirm the change. Check Windows Sound."};
inline constexpr Text missingOutput{L"Passender Audioausgang nicht verfügbar.", L"No matching audio output available."};
inline constexpr Text displayFailed{L"Primäranzeige nicht bestätigt. Fenster und Ton bleiben unverändert.", L"Could not confirm the primary display. Windows and audio were left unchanged."};
inline constexpr Text hdrUnconfirmed{L"HDR-Modus von Windows noch nicht bestätigt.", L"Windows has not confirmed the HDR mode yet."};
inline constexpr Text saveNameFailed{L"Profilname konnte nicht gespeichert werden.", L"Could not save the profile name."};
inline constexpr Text startupFailed{L"Autostart konnte nicht geändert werden.", L"Could not change the startup setting."};
inline constexpr Text saveFailed{L"Einstellung konnte nicht gespeichert werden.", L"Could not save the setting."};
inline constexpr Text optionsFailed{L"Optionen konnten nicht geöffnet werden.", L"Could not open options."};
inline constexpr Text displayError{L"Windows meldet Fehler ", L"Windows error "};
inline constexpr Text checkSettings{L". Bitte die Anzeigeeinstellungen prüfen.", L". Check your display settings."};
inline constexpr Text displayUnavailable{L"Bildschirm nicht verfügbar.", L"Display unavailable."};
inline constexpr Text displayGone{L"Bildschirm nicht mehr verfügbar.", L"Display no longer available."};
inline constexpr Text noPrimary{L"Primäranzeige nicht gefunden.", L"Primary display not found."};
inline constexpr Text audioError{L"Windows-Audiofehler 0x%08X. Bitte „Windows-Sound“ öffnen.", L"Windows audio error 0x%08X. Open Windows Sound."};
inline constexpr Text audioUnavailable{L"Audioausgang nicht verfügbar. Bitte „Windows-Sound“ öffnen.", L"Audio output unavailable. Open Windows Sound."};
inline constexpr Text noPcm{L"Kein PCM-Ausgang. Bitte „Windows-Sound“ öffnen.", L"No PCM output. Open Windows Sound."};
inline constexpr Text formatFailed{L"Format vom Treiber nicht bestätigt. Bitte „Windows-Sound“ öffnen.", L"The driver did not confirm the format. Open Windows Sound."};

inline std::wstring activate(const std::wstring &name) {
    return english ? L"Switch to "+name : L"Zu "+name+L" wechseln";
}

inline std::wstring moveResult(int moved,int failed) {
    if (!failed) return {};
    if (english) {
        auto result=std::to_wstring(failed)+(failed==1 ? L" window" : L" windows");
        return result+L" could not be moved.";
    }
    return std::to_wstring(moved)+L" Fenster angefordert, "+std::to_wstring(failed)+L" nicht verschiebbar.";
}
}
