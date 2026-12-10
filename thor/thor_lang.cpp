// Our panel's text in the game's own language: the 3DS system language the game is given (3dsrecomp's cfg service,
// RECOMP_LANGUAGE: 1 English, the default; 2 French, 3 German, 4 Italian, 5 Spanish, 9 Portuguese). Any other
// language, or a text with no translation, stays in English, as the game itself does.
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

#include "thor_panel.h"

namespace {
enum { FR, DE, IT, ES, PT, N };
struct Tr {
    const char *t[N];
};
// keys: the English text, or "context|English" where one English word needs different translations
const std::map<std::string, Tr> &table() {
    static const std::map<std::string, Tr> t = {
        {"Options", {{"Options", "Optionen", "Opzioni", "Opciones", "Opções"}}},
        {"Back", {{"Retour", "Zurück", "Indietro", "Volver", "Voltar"}}},
        {"Hacks", {{"Hacks", "Hacks", "Hack", "Hacks", "Hacks"}}},
        {"Skip story scenes", {{"Passer les scènes", "Szenen überspringen", "Salta le scene", "Saltar escenas", "Pular cenas"}}},
        {"with START, while one plays",
         {{"avec START, pendant la scène", "mit START, während sie läuft", "con START, durante la scena",
           "con START, durante la escena", "com START, durante a cena"}}},
        {"START: skip the scene",
         {{"START : passer la scène", "START: Szene überspringen", "START: salta la scena", "START: saltar escena",
           "START: pular a cena"}}},
        {"Skipping the scene…",
         {{"La scène passe…", "Szene wird übersprungen…", "Salto la scena…", "Saltando la escena…", "Pulando a cena…"}}},
        {"Game speed", {{"Vitesse du jeu", "Spieltempo", "Velocità di gioco", "Velocidad del juego", "Velocidade do jogo"}}},
        {"speed|Normal", {{"normale", "normal", "normale", "normal", "normal"}}},
        {"everything, music and voices included",
         {{"tout, musique et voix comprises", "alles, auch Musik und Stimmen", "tutto, musica e voci comprese",
           "todo, música y voces incluidas", "tudo, música e vozes incluídas"}}},
        {"The game is paused while the options are open.",
         {{"Le jeu est en pause pendant les options.", "Das Spiel pausiert, solange die Optionen offen sind.",
           "Il gioco è in pausa mentre le opzioni sono aperte.", "El juego está en pausa mientras las opciones están abiertas.",
           "O jogo fica pausado enquanto as opções estão abertas."}}},
        {"Graphics quality", {{"Qualité graphique", "Grafikqualität", "Qualità grafica", "Calidad gráfica", "Qualidade gráfica"}}},
        {"Automatic", {{"Automatique", "Automatisch", "Automatica", "Automática", "Automática"}}},
        {"quality|Original", {{"Originale", "Original", "Originale", "Original", "Original"}}},
        {"Light", {{"Légère", "Leicht", "Leggera", "Ligera", "Leve"}}},
        {"Balanced", {{"Équilibrée", "Ausgewogen", "Bilanciata", "Equilibrada", "Equilibrada"}}},
        {"High", {{"Élevée", "Hoch", "Alta", "Alta", "Alta"}}},
        {"Smooth edges", {{"Bords lisses", "Glatte Kanten", "Bordi smussati", "Bordes suaves", "Bordas suaves"}}},
        {"edges|Off", {{"Désactivés", "Aus", "Disattivati", "Desactivados", "Desligadas"}}},
        {"after restarting the game",
         {{"après redémarrage du jeu", "nach Neustart des Spiels", "dopo il riavvio del gioco", "al reiniciar el juego",
           "vale ao reabrir o jogo"}}},
        {"Bottom screen sharpness",
         {{"Netteté de l'écran du bas", "Schärfe unten", "Nitidezza schermo inferiore", "Nitidez de la pantalla inferior",
           "Nitidez da tela de baixo"}}},
        {"Low", {{"Faible", "Niedrig", "Bassa", "Baja", "Baixa"}}},
        {"Medium", {{"Moyenne", "Mittel", "Media", "Media", "Média"}}},
        {"Textures", {{"Textures", "Texturen", "Texture", "Texturas", "Texturas"}}},
        {"Top screen", {{"Écran du haut", "Oberer Bildschirm", "Schermo superiore", "Pantalla superior", "Tela de cima"}}},
        {"Widescreen", {{"Panoramique", "Breitbild", "Panoramico", "Panorámica", "Panorâmica"}}},
        {"screen|Original", {{"Original", "Original", "Originale", "Original", "Original"}}},
        {"textures|Original", {{"Originales", "Original", "Originali", "Originales", "Originais"}}},
        {"Sharp", {{"Nettes", "Scharf", "Nitide", "Nítidas", "Nítidas"}}},
        {"Smooth", {{"Lisses", "Weich", "Morbide", "Suaves", "Suaves"}}},
        {"Camera on the right stick",
         {{"Caméra au stick droit", "Kamera am rechten Stick", "Telecamera sullo stick destro", "Cámara en el stick derecho",
           "Câmera no analógico direito"}}},
        {"camera|On", {{"Activée", "An", "Attiva", "Activada", "Ligada"}}},
        {"camera|Off", {{"Désactivée", "Aus", "Disattivata", "Desactivada", "Desligada"}}},
        {"Camera up and down",
         {{"Caméra haut et bas", "Kamera hoch und runter", "Telecamera su e giù", "Cámara arriba y abajo", "Câmera para cima e baixo"}}},
        {"camera|Normal", {{"Normale", "Normal", "Normale", "Normal", "Normal"}}},
        {"Inverted", {{"Inversée", "Invertiert", "Invertita", "Invertida", "Invertida"}}},
        {"Volume", {{"Volume", "Lautstärke", "Volume", "Volumen", "Volume"}}},
        {"Mute", {{"Muet", "Stumm", "Muto", "Silencio", "Mudo"}}},
        {"Show FPS", {{"Afficher les FPS", "FPS anzeigen", "Mostra FPS", "Mostrar FPS", "Mostrar FPS"}}},
        {"On", {{"Activé", "An", "Attivo", "Activado", "Ligado"}}},
        {"Off", {{"Désactivé", "Aus", "Disattivato", "Desactivado", "Desligado"}}},
    };
    return t;
}

int game_language() {  // our column for the game's language, or -1: English
    static const int col = [] {
        const char *l = getenv("RECOMP_LANGUAGE");
        switch (l ? atoi(l) : 1) {
        case 2: return (int)FR;
        case 3: return (int)DE;
        case 4: return (int)IT;
        case 5: return (int)ES;
        case 9: return (int)PT;
        default: return -1;
        }
    }();
    return col;
}
}  // namespace

const char *tr(const char *key) {
    const int col = game_language();
    if (col >= 0) {
        auto it = table().find(key);
        if (it != table().end()) return it->second.t[col];
    }
    const char *bar = strchr(key, '|');  // (English: the text after a context)
    return bar ? bar + 1 : key;
}
