#include "core/application.h"

// Einstiegspunkt: Erstellt die Anwendung, initialisiert SDL/OpenGL/ImGui
// und startet die Hauptschleife. Fehler bei der Initialisierung beenden das Programm.
int main() {
    Application app;
    if (!app.initialize()) return 1;
    app.run();
    return 0;
}
