// ImGui-basierte Nutzer-Oberfläche.
//
// Alle Tabs (Properties, Camera, Generator, Erosion, Save/Load, …) sind in render()
// zusammengefasst. Die UI greift über den AppContext direkt auf die Zustände zu
// und löst Änderungen über Callbacks (updateTerrainMesh, saveFile, loadFile) aus.
#pragma once

#include <functional>
#include <string>
#include <fstream>
#include <cmath>
#include <imgui.h>
#include <imgui_impl_sdl2.h>
#include <imgui_impl_opengl3.h>

#include "../core/application_state.h"
#include "../core/param_conversion.h"
#include "../core/terrain_utils.h"
#include "../core/layer_map.h"
#include "../terrain/geologik_generator.h"
#include "../terrain/erosion_system.h"
#include "../rendering/vertexpool.h"

// Aggregiert Zeiger auf alle Teilzustände sowie Callbacks für Mesh-Update und Datei-I/O.
// Wird von Application::buildAppContext() befüllt und an UserInterface weitergegeben.
struct AppContext {
    // Zustandszeiger auf UI-seitig veränderbare Parameter
    AppState::TerrainGenParams*       terrainParams    = nullptr;
    const AppState::TerrainGenParams* originalDefaults = nullptr;
    AppState::ErosionState*           erosionState     = nullptr;
    AppState::VisualizationState*     visState         = nullptr;
    AppState::CameraState*            cameraState      = nullptr;
    AppState::SaveDialogState*        saveDialog       = nullptr;
    AppState::LoadDialogState*        loadDialog       = nullptr;

    // Zeiger auf die Simulation-Objekte
    GeologikGenerator* generator    = nullptr;
    ErosionSystem*     erosionSystem = nullptr;
    VertexPool*        vertexPool    = nullptr;
    LayerMap**         layerMap      = nullptr;  // Doppelzeiger, da der Zeiger nach Neugenerierung wechseln kann

    // Höhenbereich des aktuellen Terrains (dm), für Slice-Slider und Kamera
    float* minHeight      = nullptr;
    float* maxHeight      = nullptr;
    float* autoScaleValue = nullptr;
    bool*  useAutoScale   = nullptr;

    bool* regenerating = nullptr;  // Wenn true, löst die Application am Anfang des nächsten Frames eine Neugenerierung aus

    // Callbacks für Aktionen die Application-seitige GPU/CPU-Arbeit erfordern
    std::function<void(bool)>          updateTerrainMesh;  // bool = Normalen neu berechnen
    std::function<void(const char*)>   saveFile;
    std::function<bool(const char*)>   loadFile;
};

class UserInterface {
public:
    explicit UserInterface(AppContext& ctx) : ctx_(ctx) {}

    

    void render() {
        
        auto& terrainParams    = *ctx_.terrainParams;
        auto& erosionState     = *ctx_.erosionState;
        auto& visState         = *ctx_.visState;
        auto& cameraState      = *ctx_.cameraState;
        auto& saveDialog       = *ctx_.saveDialog;
        auto& loadDialog       = *ctx_.loadDialog;
        auto& geologikGenerator = *ctx_.generator;
        (void)geologikGenerator;  
        auto& erosionSystem    = *ctx_.erosionSystem;
        auto& vertexPool       = *ctx_.vertexPool;
        LayerMap* layerMapPtr  = *ctx_.layerMap;
        float& minHeight       = *ctx_.minHeight;
        float& maxHeight       = *ctx_.maxHeight;
        float& autoScaleValue  = *ctx_.autoScaleValue;
        bool& useAutoScale     = *ctx_.useAutoScale;
        bool& regenerating     = *ctx_.regenerating;
        const auto& originalDefaults = *ctx_.originalDefaults;

        auto dim = layerMapPtr->getDimensions();

        auto updateTerrainMesh = [this](bool normals) { ctx_.updateTerrainMesh(normals); };

        
        
        
        ImGui::Begin("LayerMap Controls");
        ImGui::SetWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
        ImGui::SetWindowSize(ImVec2(340, 720), ImGuiCond_FirstUseEver);

        if (ImGui::BeginTabBar("MainTabs")) {

            // ─── ÜBERSICHT-TAB ─────────────────────────────────────────────
            // Wird beim ersten Start geöffnet. Schnellzugriff auf die
            // wichtigsten Aktionen und Referenz für alle Tastenkürzel.
            if (ImGui::BeginTabItem("Start")) {

                ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.6f, 1.0f), "Geo-Logik");
                ImGui::SameLine();
                ImGui::TextDisabled("GPU Erosionssimulation");
                ImGui::Separator();

                // ── Simulation Start / Stop ──────────────────────────────
                ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.4f, 1.0f), "SIMULATION");
                if (erosionState.running) {
                    if (ImGui::Button("Stop", ImVec2(72, 28)))
                        erosionState.running = false;
                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(0.1f, 1.0f, 0.4f, 1.0f), "LÄUFT");
                } else {
                    if (ImGui::Button("Start", ImVec2(72, 28)))
                        erosionState.running = true;
                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(0.9f, 0.3f, 0.3f, 1.0f), "GESTOPPT");
                }
                ImGui::SameLine();
                ImGui::TextDisabled("[Leertaste]");

                ImGui::Text("Iterationen: %d", erosionState.iterations);
                ImGui::SetNextItemWidth(-1);
                ImGui::SliderInt("##speed_ov", &erosionState.speed, 1, 100, "Iter/Frame: %d");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Anzahl Erosions-Iterationen pro Frame.\n"
                        "1 = langsam (flüssige Darstellung)\n"
                        "50 = Standard | 100 = schnell");
                ImGui::Separator();

                // ── Schnellstart Welt-Generierung ────────────────────────
                ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "WELT GENERIEREN");

                ImGui::TextDisabled("Seed");
                ImGui::SetNextItemWidth(-1);
                ImGui::SliderInt("##seed_ov", &terrainParams.seed,
                    Config::Terrain::MIN_SEED, Config::Terrain::MAX_SEED);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Gleicher Seed = gleiche Welt.\n"
                        "Detaillierte Noise-Konfiguration im Tab \"🏔 Terrain\".");

                ImGui::TextDisabled("Größe (quadratisch)");
                ImGui::SetNextItemWidth(-1);
                if (ImGui::SliderInt("##size_ov", &terrainParams.width,
                        Config::Terrain::MIN_SIZE, Config::Terrain::MAX_SIZE)) {
                    // Im Überblicks-Tab ist die Dimension immer quadratisch
                    terrainParams.height = terrainParams.width;
                }
                ImGui::SameLine();
                ImGui::TextDisabled("%dx%d", terrainParams.width, terrainParams.height);

                if (ImGui::Button("TERRAIN GENERIEREN", ImVec2(-1, 32)))
                    regenerating = true;
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Generiert eine neue Welt mit obigen Parametern.\n"
                        "Alle laufenden Erosionsdaten gehen verloren.");
                ImGui::Separator();

                // ── Tastenkürzel ─────────────────────────────────────────
                ImGui::TextColored(ImVec4(0.9f, 0.9f, 0.5f, 1.0f), "TASTENKUERZEL");
                if (ImGui::BeginTable("##controls_tbl", 2,
                        ImGuiTableFlags_BordersInnerV |
                        ImGuiTableFlags_RowBg        |
                        ImGuiTableFlags_SizingFixedFit)) {
                    ImGui::TableSetupColumn("Taste",  ImGuiTableColumnFlags_WidthFixed,   95.0f);
                    ImGui::TableSetupColumn("Aktion", ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableHeadersRow();

                    struct { const char* key; const char* action; } keys[] = {
                        { "Leertaste",    "Simulation Start / Stop"        },
                        { "P",           "Einmalig Regen"                  },
                        { "M",           "Einmalig Schnee schmelzen"       },
                        { "N",           "Einmalig Wasser verdunsten"      },
                        { "W",           "Wireframe umschalten"            },
                        { "S",           "Slice umschalten"                },
                        { "Pfeiltasten", "Kamera verschieben"              },
                        { "Mausrad",     "Zoom"                           },
                        { "LMB+Ziehen",  "Kamera drehen"                  },
                        { "Esc",         "Beenden"                        },
                    };
                    for (auto& k : keys) {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::TextUnformatted(k.key);
                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextUnformatted(k.action);
                    }
                    ImGui::EndTable();
                }
                ImGui::Separator();

                // ── Tab-Übersicht ────────────────────────────────────────
                ImGui::TextColored(ImVec4(0.9f, 0.9f, 0.5f, 1.0f), "TABS");
                if (ImGui::BeginTable("##tabs_tbl", 2,
                        ImGuiTableFlags_BordersInnerV |
                        ImGuiTableFlags_RowBg        |
                        ImGuiTableFlags_SizingFixedFit)) {
                    ImGui::TableSetupColumn("Tab",    ImGuiTableColumnFlags_WidthFixed,  110.0f);
                    ImGui::TableSetupColumn("Inhalt", ImGuiTableColumnFlags_WidthStretch);

                    struct { const char* tab; const char* desc; } tabs[] = {
                        { "Properties",   "Dimensionen, Höhen, Stats"            },
                        { "Scale+Slice",  "Vertikale Skalierung, Querschnitt"    },
                        { "Kamera",       "Orbit-Kamera konfigurieren"           },
                        { "Visibility",   "Visualisierungsmodus, Layer"          },
                        { "Terrain",      "Noise, Biome, Klima, Speichern"       },
                        { "Erosion",      "Fluss, Schnee, Klima (experimentell)" },
                    };
                    for (auto& t : tabs) {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::TextUnformatted(t.tab);
                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextDisabled("%s", t.desc);
                    }
                    ImGui::EndTable();
                }

                ImGui::EndTabItem();
            }

            
            
            
            if (ImGui::BeginTabItem("Properties")) {
                ImGui::Text("Map Eigenschaften");
                ImGui::Separator();
                ImGui::Text("Dimensionen: %d x %d", layerMapPtr->dim.x, layerMapPtr->dim.y);
                ImGui::Text("Sections (benutzt): %d", layerMapPtr->pool.count());
                ImGui::Text("VertexPool: %d Vertices", vertexPool.getVertexCount());
                ImGui::Separator();
                ImGui::Text("Höhen-Bereich:");
                ImGui::Text("  Min: %.1f dm", minHeight);
                ImGui::Text("  Max: %.1f dm", maxHeight);
                ImGui::Text("  Range: %.1f dm", maxHeight - minHeight);
                ImGui::Separator();
                ImGui::Text("Aktuell skaliert:");
                ImGui::Text("  Min: %.1f", minHeight * visState.currentScale);
                ImGui::Text("  Max: %.1f", maxHeight * visState.currentScale);
                ImGui::EndTabItem();
            }

            
            
            
            if (ImGui::BeginTabItem("SCALE & SLICE")) {
                bool needsUpdate = false;

                ImGui::Text("Vertikale Skalierung");
                ImGui::Separator();
                ImGui::Text("Terrain-Höhe: %.1f - %.1f dm", minHeight, maxHeight);
                ImGui::Text("Skaliert: %.1f - %.1f dm",
                    minHeight * visState.currentScale, maxHeight * visState.currentScale);
                ImGui::Separator();

                if (ImGui::Checkbox("Auto-Scale", &useAutoScale)) {
                    if (useAutoScale) {
                        autoScaleValue = TerrainUtils::calculateAutoScale(dim.x, dim.y);
                        visState.currentScale = autoScaleValue;
                        needsUpdate = true;
                    }
                }
                ImGui::SameLine();
                ImGui::TextDisabled("(?)");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Auto: 0.01 bei 512x512, linear skalierend");

                ImGui::Separator();

                if (!useAutoScale) {
                    if (ImGui::SliderFloat("SCALE (Manuell)", &visState.currentScale,
                            Config::Visualization::MIN_SCALE, Config::Visualization::MAX_SCALE,
                            "%.4f", ImGuiSliderFlags_Logarithmic))
                        needsUpdate = true;
                } else {
                    ImGui::BeginDisabled();
                    ImGui::SliderFloat("SCALE (Auto)", &visState.currentScale,
                        Config::Visualization::MIN_SCALE, Config::Visualization::MAX_SCALE,
                        "%.4f", ImGuiSliderFlags_Logarithmic);
                    ImGui::EndDisabled();
                }

                if (ImGui::Button("Preset (0.01)")) {
                    useAutoScale = false;
                    visState.currentScale = 0.01f;
                    needsUpdate = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("Reset Auto-Scale")) {
                    useAutoScale = true;
                    autoScaleValue = TerrainUtils::calculateAutoScale(dim.x, dim.y);
                    visState.currentScale = autoScaleValue;
                    needsUpdate = true;
                }

                if (useAutoScale)
                    ImGui::Text("Auto-Scale: %.5f (%dx%d)", autoScaleValue, dim.x, dim.y);
                else
                    ImGui::Text("Manuelle Skalierung: %.4fx", visState.currentScale);

                ImGui::Separator();
                ImGui::Text("Terrain-Querschnitt");

                if (ImGui::Checkbox("SLICE aktiviert", &visState.sliceEnabled)) {
                    visState.currentSlice = visState.sliceEnabled ? maxHeight * 0.5f : 999999.0f;
                    needsUpdate = true;
                }

                if (visState.sliceEnabled) {
                    if (ImGui::SliderFloat("SLICE Höhe (dm)", &visState.currentSlice, 0.0f, maxHeight * 1.2f))
                        needsUpdate = true;
                    ImGui::Text("Zeigt Terrain-Querschnitt bei %.1f dm (%.1f m)",
                        visState.currentSlice, visState.currentSlice / 10.0f);
                    ImGui::Text("Alle Schichten über dieser Höhe werden entfernt");
                }

                if (needsUpdate)
                    updateTerrainMesh(false);

                ImGui::EndTabItem();
            }

            
            
            
            if (ImGui::BeginTabItem("Kamera")) {
                ImGui::Text("Kamera-Einstellungen");
                ImGui::Separator();

                ImGui::Text("Orbit-Parameter");
                ImGui::SliderFloat("Distanz",         &cameraState.distance, Config::Camera::MIN_DISTANCE, Config::Camera::MAX_DISTANCE);
                ImGui::SliderFloat("Angle X (Pitch)", &cameraState.angleX,   Config::Camera::PITCH_MIN, Config::Camera::PITCH_MAX);
                ImGui::SliderFloat("Angle Y (Yaw)",   &cameraState.angleY,   Config::Camera::YAW_MIN,   Config::Camera::YAW_MAX);

                ImGui::Separator();
                ImGui::Text("Parallele Verschiebung (Offset)");
                ImGui::SliderFloat("Offset X", &cameraState.offsetX, -500.0f, 500.0f);
                ImGui::SliderFloat("Offset Z", &cameraState.offsetZ, -500.0f, 500.0f);
                if (ImGui::Button("Reset Offset"))
                    cameraState.resetOffset();
                ImGui::TextWrapped("Tipp: Nutze Pfeiltasten für feinere Kontrolle!");

                ImGui::Separator();
                ImGui::Text("Steuerung:");
                ImGui::BulletText("Maus-Rad: Zoom");
                ImGui::BulletText("Linke Maustaste + Ziehen: Drehen");
                ImGui::BulletText("W-Taste: Wireframe umschalten");
                ImGui::BulletText("S-Taste: SLICE umschalten");

                ImGui::EndTabItem();
            }

            
            
            
            if (ImGui::BeginTabItem("World-Visibility")) {
                ImGui::Text("Visualisierung & Schichten");
                ImGui::Separator();

                ImGui::Text("Visualisierungs-Modus:");
                const char* vizModes[] = {
                    "Schichten (Layer)",
                    "Feuchtigkeit (Basis)",
                    "Temperatur (Basis)",
                    "Feuchtigkeit (Effektiv)",
                    "Temperatur (Effektiv)",
                    "Neigung (Slope)",
                    "Hangausrichtung (Aspect)",
                    "Windrichtung (Wind)"
                };
                int currentMode = static_cast<int>(visState.vizMode);
                if (ImGui::Combo("##VizMode", &currentMode, vizModes, IM_ARRAYSIZE(vizModes))) {
                    visState.vizMode = static_cast<AppState::VisualizationMode>(currentMode);
                    updateTerrainMesh(false);
                    std::cout << "Visualisierungs-Modus: " << vizModes[currentMode] << "\n";
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Wähle, wie das Terrain dargestellt wird");

                if (visState.vizMode == AppState::VIZ_ASPECT || visState.vizMode == AppState::VIZ_WIND_DIRECTION) {
                    ImGui::Separator();
                    ImGui::Text("Farbkodierung Himmelsrichtungen:");
                    ImGui::Columns(2, NULL, false);
                    ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.5f, 1.0f), "●"); ImGui::SameLine();
                    ImGui::Text("Nord (0°)");
                    ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.5f, 1.0f), "●"); ImGui::SameLine();
                    ImGui::Text("Ost (90°)");
                    ImGui::NextColumn();
                    ImGui::TextColored(ImVec4(0.5f, 1.0f, 1.0f, 1.0f), "●"); ImGui::SameLine();
                    ImGui::Text("Süd (180°)");
                    ImGui::TextColored(ImVec4(1.0f, 0.5f, 1.0f, 1.0f), "●"); ImGui::SameLine();
                    ImGui::Text("West (270°)");
                    ImGui::Columns(1);
                    if (visState.vizMode == AppState::VIZ_ASPECT)
                        ImGui::TextWrapped("Hangausrichtung: Zeigt in welche Richtung der Hang exponiert ist.");
                    else
                        ImGui::TextWrapped("Windrichtung: Zeigt aus welcher Richtung der Wind kommt (0-360°).");
                }

                ImGui::Separator();
                ImGui::Text("Auto-Normalisierung");
                ImGui::TextWrapped("Skaliere Map-Werte auf [0,1] für besseren Kontrast");

                bool normChanged = false;
                if (ImGui::Checkbox("Feuchtigkeit (Basis)##norm",        &visState.autoNormalizeMoisture))     normChanged = true;
                if (ImGui::Checkbox("Temperatur (Basis)##norm",          &visState.autoNormalizeTemperature))  normChanged = true;
                if (ImGui::Checkbox("Feuchtigkeit (Effektiv)##norm",     &visState.autoNormalizeMoistureEff))  normChanged = true;
                if (ImGui::Checkbox("Temperatur (Effektiv)##norm",       &visState.autoNormalizeTemperatureEff)) normChanged = true;
                if (ImGui::Checkbox("Neigung (Slope)##norm",             &visState.autoNormalizeSlope))        normChanged = true;
                if (normChanged) updateTerrainMesh(false);

                ImGui::Separator();
                ImGui::Text("Layer-Sichtbarkeit");
                ImGui::Text("Blende Sediment-Typen aus, um");
                ImGui::Text("darunter liegende Schichten zu sehen.");
                ImGui::Separator();

                bool visibilityChanged = false;
                if (ImGui::Checkbox("SNOW (Schnee)",           &visState.layerVisible[0])) visibilityChanged = true;
                if (ImGui::Checkbox("WATER (Wasser)",          &visState.layerVisible[1])) visibilityChanged = true;
                if (ImGui::Checkbox("GRASS (Gras)",            &visState.layerVisible[2])) visibilityChanged = true;
                if (ImGui::Checkbox("SOIL (Erde)",             &visState.layerVisible[3])) visibilityChanged = true;
                if (ImGui::Checkbox("SAND (Sand)",             &visState.layerVisible[4])) visibilityChanged = true;
                if (ImGui::Checkbox("LIMESTONE (Kalkstein)",   &visState.layerVisible[5])) visibilityChanged = true;
                if (ImGui::Checkbox("STONE (Stein)",           &visState.layerVisible[6])) visibilityChanged = true;
                if (ImGui::Checkbox("BEDROCK (Grundgestein)",  &visState.layerVisible[7])) visibilityChanged = true;

                ImGui::Separator();
                if (ImGui::Button("Alle anzeigen")) { visState.setAllLayersVisible(true);  visibilityChanged = true; }
                ImGui::SameLine();
                if (ImGui::Button("Alle ausblenden")) { visState.setAllLayersVisible(false); visibilityChanged = true; }

                if (visibilityChanged) {
                    updateTerrainMesh(true);
                    std::cout << "Layer-Sichtbarkeit aktualisiert\n";
                }

                ImGui::EndTabItem();
            }

            
            
            
            if (ImGui::BeginTabItem("Terrain")) {

                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.4f, 0.8f, 1.0f, 1.0f));
                ImGui::Text("BASIS-EINSTELLUNGEN");
                ImGui::PopStyleColor();
                ImGui::Separator();

                ImGui::Checkbox("Dimensionen koppeln", &terrainParams.coupleDimensions);
                ImGui::SameLine();
                ImGui::Checkbox("Power-of-2 erzwingen", &terrainParams.enforcePowerOf2);
                if (terrainParams.enforcePowerOf2)
                    ImGui::TextColored(ImVec4(0.7f, 0.9f, 1.0f, 1.0f),
                        "Power-of-2: Optimale Performance (16, 32, 64, 128, 256, 512, 1024, 2048)");

                int prevW = terrainParams.width;
                int prevH = terrainParams.height;
                ImGui::SliderInt("Breite", &terrainParams.width, Config::Terrain::MIN_SIZE, Config::Terrain::MAX_SIZE);
                if (!terrainParams.coupleDimensions) {
                    ImGui::SliderInt("Höhe", &terrainParams.height, Config::Terrain::MIN_SIZE, Config::Terrain::MAX_SIZE);
                } else {
                    if (terrainParams.width != prevW) terrainParams.height = terrainParams.width;
                    ImGui::BeginDisabled();
                    ImGui::SliderInt("Höhe", &terrainParams.height, Config::Terrain::MIN_SIZE, Config::Terrain::MAX_SIZE);
                    ImGui::EndDisabled();
                }
                if (terrainParams.enforcePowerOf2) {
                    if (terrainParams.width != prevW) {
                        terrainParams.width = TerrainUtils::roundToPowerOf2(terrainParams.width);
                        if (terrainParams.coupleDimensions) terrainParams.height = terrainParams.width;
                    }
                    if (!terrainParams.coupleDimensions && terrainParams.height != prevH)
                        terrainParams.height = TerrainUtils::roundToPowerOf2(terrainParams.height);
                }

                ImGui::Separator();
                ImGui::Text("Basis-Seed:");
                ImGui::SetNextItemWidth(200);
                ImGui::SliderInt("##Seed", &terrainParams.seed, Config::Terrain::MIN_SEED, Config::Terrain::MAX_SEED);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Random-Seed für reproduzierbare Welten\nJeder Layer: seed + layerType * 1000");

                ImGui::Separator();
                ImGui::Spacing();

                if (ImGui::Button("Reset auf Defaults", ImVec2(200, 30)))
                    terrainParams.resetToDefaults();
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Setzt ALLE Parameter (Dimensionen, Seed, Noise, Layer-Ranges)\nauf die Werte aus geologik_config.h zurück");

                ImGui::SameLine();

                if (ImGui::Button("TERRAIN GENERIEREN", ImVec2(250, 40)))
                    regenerating = true;
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Generiert Terrain mit aktuellen Parametern");

                ImGui::Separator();
                ImGui::Spacing();

                
                if (ImGui::CollapsingHeader("LAYER-KONFIGURATION", ImGuiTreeNodeFlags_None)) {
                    ImGui::Indent();
                    ImGui::TextWrapped("Jeder Layer hat eigene Noise-Parameter und optionale Region-Maps.");
                    ImGui::Spacing();

                    if (ImGui::Button("Reset All Layers to Defaults")) {
                        for (int i = 0; i < 8; i++) {
                            terrainParams.layerMinHeight[i]          = originalDefaults.layerMinHeight[i];
                            terrainParams.layerMaxHeight[i]          = originalDefaults.layerMaxHeight[i];
                            terrainParams.layerGenerationEnabled[i]  = originalDefaults.layerGenerationEnabled[i];
                            terrainParams.layerInitialInfluence[i]   = originalDefaults.layerInitialInfluence[i];
                            terrainParams.layerScaleGradient[i]      = originalDefaults.layerScaleGradient[i];
                            terrainParams.layerUseRegionMap[i]       = originalDefaults.layerUseRegionMap[i];
                            terrainParams.layerRegionThreshold[i]    = originalDefaults.layerRegionThreshold[i];
                        }
                    }

                    const char* layerNames[8] = {"SNOW","WATER","GRASS","SOIL","SAND","LIMESTONE","STONE","BEDROCK"};
                    for (int i = 0; i < 8; i++) {
                        ImGui::PushID(i);
                        if (ImGui::TreeNode(layerNames[i])) {
                            ImGui::Checkbox("Generieren", &terrainParams.layerGenerationEnabled[i]);
                            ImGui::Separator();
                            ImGui::Text("Height Range (dm)");
                            ImGui::Text("Min Height"); ImGui::SetNextItemWidth(150);
                            ImGui::InputInt("##MinHeight", &terrainParams.layerMinHeight[i], 1, 5);
                            ImGui::SameLine(); ImGui::Text("(%.1f m)", terrainParams.layerMinHeight[i] / 10.0f);
                            ImGui::Text("Max Height"); ImGui::SetNextItemWidth(150);
                            ImGui::InputInt("##MaxHeight", &terrainParams.layerMaxHeight[i], 1, 5);
                            ImGui::SameLine(); ImGui::Text("(%.1f m)", terrainParams.layerMaxHeight[i] / 10.0f);
                            ImGui::Separator();
                            ImGui::Text("Noise-Parameter");
                            ImGui::SliderFloat("Initial Influence", &terrainParams.layerInitialInfluence[i],
                                Config::Geologik::MIN_INITIAL_INFLUENCE, Config::Geologik::MAX_INITIAL_INFLUENCE, "%.2f");
                            if (ImGui::IsItemHovered())
                                ImGui::SetTooltip("Start-Verhältnis: 0.5 = 50%% Parent, 50%% Noise\nBestimmt Kohärenz der ersten Iterationen");
                            ImGui::SliderFloat("Scale Gradient", &terrainParams.layerScaleGradient[i],
                                Config::Geologik::MIN_SCALE_GRADIENT, Config::Geologik::MAX_SCALE_GRADIENT, "%.2f");
                            if (ImGui::IsItemHovered())
                                ImGui::SetTooltip("Wie schnell Parent-Einfluss wächst\nHöher = größere kohärente Strukturen");
                            ImGui::Separator();
                            ImGui::Checkbox("Use Region Map", &terrainParams.layerUseRegionMap[i]);
                            if (ImGui::IsItemHovered())
                                ImGui::SetTooltip("Region-Map begrenzt Vorkommen auf bestimmte Regionen\n(für sedimentäre/verwitterungsbedingte Schichten)");
                            if (terrainParams.layerUseRegionMap[i]) {
                                ImGui::SliderFloat("Region Threshold", &terrainParams.layerRegionThreshold[i], 0.0f, 1.0f, "%.2f");
                                if (ImGui::IsItemHovered())
                                    ImGui::SetTooltip("Layer nur wo Region-Noise > Threshold\n(höher = seltener)");
                            }
                            ImGui::Separator();
                            if (ImGui::Button("Reset to Default")) {
                                terrainParams.layerMinHeight[i]         = originalDefaults.layerMinHeight[i];
                                terrainParams.layerMaxHeight[i]         = originalDefaults.layerMaxHeight[i];
                                terrainParams.layerGenerationEnabled[i] = originalDefaults.layerGenerationEnabled[i];
                                terrainParams.layerInitialInfluence[i]  = originalDefaults.layerInitialInfluence[i];
                                terrainParams.layerScaleGradient[i]     = originalDefaults.layerScaleGradient[i];
                                terrainParams.layerUseRegionMap[i]      = originalDefaults.layerUseRegionMap[i];
                                terrainParams.layerRegionThreshold[i]   = originalDefaults.layerRegionThreshold[i];
                            }
                            ImGui::TreePop();
                        }
                        ImGui::PopID();
                    }

                    ImGui::Separator();
                    ImGui::Text("Klima-Maps");
                    ImGui::TextWrapped("Multi-Scale-Noise für klimatische Bedingungen (Feuchtigkeit & Temperatur)");

                    if (ImGui::TreeNode("Feuchtigkeit (Moisture)")) {
                        ImGui::SliderFloat("Initial Influence##Moisture", &terrainParams.moistureInitialInfluence, 0.0f, 1.0f, "%.2f");
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Start-Verhältnis Parent/Noise. Höher = glattere Strukturen");
                        ImGui::SliderFloat("Scale Gradient##Moisture",   &terrainParams.moistureScaleGradient,    0.0f, 1.0f, "%.2f");
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Wie schnell Parent-Einfluss wächst\nHöher = größere kohärente Strukturen");
                        ImGui::TreePop();
                    }
                    if (ImGui::TreeNode("Temperatur (Temperature)")) {
                        ImGui::SliderFloat("Initial Influence##Temp", &terrainParams.temperatureInitialInfluence, 0.0f, 1.0f, "%.2f");
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Start-Verhältnis Parent/Noise. Höher = glattere Strukturen");
                        ImGui::SliderFloat("Scale Gradient##Temp",    &terrainParams.temperatureScaleGradient,    0.0f, 1.0f, "%.2f");
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Wie schnell Parent-Einfluss wächst\nHöher = größere kohärente Strukturen");
                        ImGui::TreePop();
                    }
                    if (ImGui::TreeNode("Windrichtung (Wind Direction) [Phase 6]")) {
                        ImGui::SliderFloat("Initial Influence##Wind", &terrainParams.windDirectionInitialInfluence, 0.0f, 1.0f, "%.2f");
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Start-Verhältnis Parent/Noise. Höher = glattere Strukturen");
                        ImGui::SliderFloat("Scale Gradient##Wind",    &terrainParams.windDirectionScaleGradient,    0.0f, 1.0f, "%.2f");
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Wie schnell Parent-Einfluss wächst\nHöher = größere kohärente Windsysteme");
                        ImGui::TextColored(ImVec4(0.7f, 0.9f, 1.0f, 1.0f), "Map-Werte: 0-1 -> 0-360° (räumlich variierend)");
                        ImGui::TreePop();
                    }

                    ImGui::Separator();
                    ImGui::Text("Klimamodell-Parameter:");
                    ImGui::TextWrapped("Topographische Effekte für effektive Klimawerte");
                    ImGui::Spacing();
                    if (ImGui::TreeNode("Topographische Effekte")) {
                        ImGui::SliderFloat("Lapse Rate (°C/km)", &terrainParams.lapseRate, 0.0f, 15.0f);
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Temperaturabnahme pro 1000m Höhe (typisch: 6°C/km)");
                        ImGui::SliderFloat("Expositions-Stärke", &terrainParams.exposureStrength, 0.0f, 5.0f);
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Temperatur-Unterschied Süd-/Nordhänge (°C)");
                        ImGui::SliderFloat("Orographische Stärke", &terrainParams.orographicStrength, 0.0f, 1.0f);
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Niederschlags-Unterschied Luv-/Leeseite");
                        ImGui::Separator();
                        ImGui::Text("Terrain-Skala");
                        ImGui::SliderFloat("Pixel-Größe (dm)", &terrainParams.pixelSize, 10.0f, 500.0f, "%.0f");
                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip("Physische Größe eines Pixels in Dezimetern\n"
                                "100 dm = 10 Meter pro Pixel\n"
                                "Größere Werte -> flachere Slopes\n"
                                "Kleinere Werte -> steilere Slopes");
                        ImGui::TreePop();
                    }

                    ImGui::Unindent();
                }

                
                if (ImGui::CollapsingHeader("BIOM-REGELN", ImGuiTreeNodeFlags_None)) {
                    ImGui::Indent();
                    ImGui::TextWrapped("Diese Regeln verwenden die effektiven Klimawerte (Temperatur + Feuchtigkeit)");
                    ImGui::Spacing();

                    ImGui::Text("Gras (Grass):");
                    ImGui::SliderFloat("Min Temperatur##Grass", &terrainParams.grassMinTemperature, 0.0f, 1.0f, "%.2f");
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("Mindest-Temperatur für Gras (0=kalt, 1=heiß)\nBei Range -10°C bis +30°C: 0.2 ≈ 5°C");
                    ImGui::SliderFloat("Min Feuchtigkeit##Grass", &terrainParams.grassMinMoisture, 0.0f, 1.0f, "%.2f");
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Mindest-Feuchtigkeit für Gras (0=trocken, 1=feucht)");

                    ImGui::Separator();
                    ImGui::Text("Schnee (Snow):");
                    ImGui::SliderFloat("Max Temperatur##Snow", &terrainParams.snowMaxTemperature, 0.0f, 1.0f, "%.2f");
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("Maximal-Temperatur für Schnee (darüber schmilzt er)\nBei Range -10°C bis +30°C: 0.3 ≈ 2°C");

                    ImGui::Separator();
                    ImGui::Text("Boden (Soil):");
                    ImGui::SliderFloat("Feuchtigkeit-Faktor##Soil", &terrainParams.soilMoistureFactor, 0.0f, 2.0f, "%.2f");
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("Wie stark Feuchtigkeit die Soil-Dicke beeinflusst\n"
                            "0.0 = kein Effekt, 1.0 = starker Effekt\nFeuchtere Böden -> dickere Humusschicht");

                    ImGui::Separator();
                    ImGui::Text("Sand (Wüste):");
                    ImGui::SliderFloat("Min Temperatur##Sand", &terrainParams.sandMinTemperature, 0.0f, 1.0f, "%.2f");
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("Mindest-Temperatur für Wüsten-Sand\n"
                            "Bei Range -10°C bis +30°C: 0.6 ≈ 14°C\nKüsten-Sand ist unabhängig (Limestone-Regel)");
                    ImGui::SliderFloat("Max Feuchtigkeit##Sand", &terrainParams.sandMaxMoisture, 0.0f, 1.0f, "%.2f");
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Maximal-Feuchtigkeit für Wüsten-Sand\nWüsten sind trocken!");

                    ImGui::Unindent();
                }

                ImGui::Separator();
                ImGui::Spacing();

                
                if (regenerating) {
                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), "Generiere...");
                }

                ImGui::Separator();

                
                ImGui::Text("Datei-Verwaltung (.dat Format)");

                ImGui::PushItemWidth(200);
                ImGui::InputText("##save_filename", saveDialog.filename, sizeof(saveDialog.filename));
                ImGui::PopItemWidth();
                ImGui::SameLine();
                if (ImGui::Button("Save .dat", ImVec2(120, 30))) {
                    std::ifstream testFile(saveDialog.filename);
                    saveDialog.fileAlreadyExists = testFile.good();
                    testFile.close();
                    if (saveDialog.fileAlreadyExists) {
                        saveDialog.showDialog = true;
                    } else {
                        ctx_.saveFile(saveDialog.filename);
                    }
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Speichert die aktuelle Welt (inkl. Erosion) als .dat-Datei");

                ImGui::PushItemWidth(200);
                ImGui::InputText("##load_filename", loadDialog.filename, sizeof(loadDialog.filename));
                ImGui::PopItemWidth();
                ImGui::SameLine();
                if (ImGui::Button("Load .dat", ImVec2(120, 30))) {
                    std::ifstream testFile(loadDialog.filename);
                    bool exists = testFile.good();
                    testFile.close();
                    if (!exists) {
                        std::cout << "ERR FEHLER: Datei '" << loadDialog.filename << "' existiert nicht!\n";
                    } else {
                        ctx_.loadFile(loadDialog.filename);
                    }
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Lädt eine gespeicherte Welt aus einer .dat-Datei");

                ImGui::Separator();
                ImGui::Text("Hinweis:");
                ImGui::TextWrapped("Änderungen werden erst nach Klick auf 'Regenerieren' übernommen.");

                ImGui::EndTabItem();
            }

            
            
            
            if (ImGui::BeginTabItem("Erosion")) {
                ImGui::TextColored(ImVec4(0.3f, 0.7f, 1.0f, 1.0f), "GPU-basierte Erosions-Simulation");
                ImGui::Text("Iterationen: %d", erosionState.iterations);
                ImGui::Separator();

                // Experimentell-Hinweis: alle Slider-Parameter sind noch nicht final kalibriert;
                // die Default-Werte zeigen das aktuell beabsichtigte Verhalten.
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.1f, 1.0f),
                    "[!] Alle Parameter sind experimentell.");
                ImGui::SameLine();
                ImGui::TextDisabled("(?)");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(
                        "Die Erosionssimulation befindet sich in aktiver Entwicklung.\n"
                        "Alle Slider-Werte sind experimentell und noch nicht final kalibriert.\n\n"
                        "Die Default-Werte entsprechen dem aktuell beabsichtigten Verhalten\n"
                        "und sind der empfohlene Ausgangspunkt.");
                ImGui::Separator();

                
                ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.4f, 1.0f), "SIMULATIONS-STEUERUNG");
                if (erosionState.running) {
                    if (ImGui::Button("Stop Simulation", ImVec2(150, 30))) {
                        erosionState.running = false;
                        std::cout << "Erosions-Simulation gestoppt\n";
                    }
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Simulation pausieren  [Leertaste]");
                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "LÄUFT");
                } else {
                    if (ImGui::Button("Start Simulation", ImVec2(150, 30))) {
                        erosionState.running = true;
                        std::cout << "Erosions-Simulation gestartet\n";
                    }
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Simulation starten  [Leertaste]");
                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "GESTOPPT");
                }
                ImGui::SameLine();
                ImGui::TextDisabled("[Leertaste]");
                ImGui::SameLine();
                if (ImGui::Button("Reset", ImVec2(100, 30))) {
                    erosionState.iterations = 0;
                    std::cout << "Iterationen zurückgesetzt\n";
                }

                ImGui::SliderInt("Geschwindigkeit (Iter/Frame)", &erosionState.speed, 1, 100);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(
                        "Anzahl Erosions-Iterationen PRO FRAME (Batch-Processing).\n\n"
                        "1 = Langsam (1 Iter/Frame, flüssige Visualisierung)\n"
                        "50 = Standard (50 Iter/Frame)\n"
                        "100 = Schnell (100 Iter/Frame)\n\n"
                        "WICHTIG: Höhere Werte = Mehr Verdunstung!"
                        " (relativ zur aktuellen Wassermenge)");

                const char* flowMethods[] = {"D4 (4 Richtungen)", "D8 (8 Richtungen)"};
                int flowM = static_cast<int>(erosionState.flowMethod);
                if (ImGui::Combo("Flussmethode", &flowM, flowMethods, IM_ARRAYSIZE(flowMethods))) {
                    erosionState.flowMethod = static_cast<AppState::FlowMethod>(flowM);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("D4 = Nur N/S/E/W (schnell)\nD8 = + Diagonalen (realistischer)\n\nHinweis: Schnee nutzt immer Multi-Direction (alle 8)!");

                ImGui::Checkbox("Klima-Modulation aktivieren", &erosionState.useClimateModulation);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Temperatur/Feuchtigkeit beeinflussen Erosion & Verdunstung.\nAus = Konstant überall | An = Realistische Klima-Effekte");
                ImGui::Separator();

                
                ImGui::TextColored(ImVec4(0.5f, 0.8f, 1.0f, 1.0f), "WASSER-ZYKLUS");
                ImGui::Text("Niederschlag");
                if (ImGui::Button("Regen (klimabasiert)", ImVec2(200, 30))) {
                    (void)erosionSystem.addRain(erosionState.rainAmount, 0,
                        erosionState.snowFallThreshold,
                        erosionState.snowMeltRate,
                        erosionState.snowMeltThreshold);
                    erosionSystem.syncLayerMapFromTiles();
                    updateTerrainMesh(false);
                    std::cout << "Regen manuell hinzugefügt: " << erosionState.rainAmount << " Einheiten\n";
                }
                ImGui::SameLine();
                ImGui::TextColored(ImVec4(0.6f, 0.8f, 1.0f, 1.0f), "Taste 'P'");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(
                        "Klimabasierter Niederschlag:\n"
                        "- Kalt (<Schwelle) -> ❄ Schnee\n"
                        "- Warm (≥Schwelle) -> 💧 Regen\n"
                        "- Feucht -> Viel | Trocken -> Wenig\n\n"
                        "Regionale Unterschiede sind NORMAL!");

                ImGui::SliderFloat("Basis-Regenmenge (dm)", &erosionState.rainAmount, 1.0f, 50.0f, "%.1f");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Maximale Regenmenge in feuchten Regionen.\nWüsten (Moisture 0.0) -> 0 dm\nRegenwald (Moisture 1.0) -> volle Menge");
                ImGui::SliderInt("Regen-Intervall (Iterationen)", &erosionState.rainInterval, 0, 100);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Regen alle N Iterationen.\n0 = aus | 1 = jeden Frame | 20 = Standard");
                ImGui::Spacing();

                ImGui::Text("Verdunstung (automatisch)");
                ImGui::SliderFloat("Basis-Verdunstung (dm/Iter)", &erosionState.baseEvaporationRate,
                    Config::Erosion::MIN_BASE_EVAPORATION, Config::Erosion::MAX_BASE_EVAPORATION, "%.2f");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(
                        "Wasser verdunstet JEDE Iteration automatisch.\n\n"
                        "0.00 = AUS -> Wasser sammelt sich (Flüsse!)\n"
                        "0.10 = Wenig (lange Flüsse)\n"
                        "0.50 = Realistisch (mittlere Flüsse)\n"
                        "1.00+ = Wüste (Wasser verschwindet schnell)\n\n"
                        "Achtung: Bei hoher Geschwindigkeit!\n"
                        "50 Iter/Frame × 0.5 dm = 25 dm/Frame!");

                if (erosionState.useClimateModulation) {
                    ImGui::SliderFloat("Temperatur-Verstärkung", &erosionState.tempEvaporationFactor,
                        Config::Erosion::MIN_CLIMATE_FACTOR, Config::Erosion::MAX_TEMP_EVAPORATION_FACTOR, "%.2f");
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip(
                            "Temperatur-Multiplikator für Verdunstung:\n"
                            "Formel: Basis × (1 + Temp × Faktor × 2)\n\n"
                            "0.0 = Keine Temp-Abhängigkeit\n"
                            "0.5 = Schwach (heiß -> ~2x)\n"
                            "1.0 = Mittel (heiß -> ~3x)\n"
                            "2.0 = Stark (heiß -> ~5x)");
                }
                ImGui::Spacing();

                
                ImGui::BeginChild("WaterBalance", ImVec2(0, 100), true, ImGuiWindowFlags_None);
                ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.6f, 1.0f), "WASSER-BILANZ (Live)");
                float rainPerIter  = (erosionState.rainInterval > 0) ? erosionState.rainAmount / float(erosionState.rainInterval) : 0.0f;
                float rainPerFrame = rainPerIter * float(erosionState.speed);
                float avgTemp = 0.5f;
                float evapMultiplier = erosionState.useClimateModulation ?
                    (1.0f + avgTemp * erosionState.tempEvaporationFactor * 2.0f) : 1.0f;
                float evapRatePerIter  = erosionState.baseEvaporationRate * evapMultiplier;
                float evapRatePerFrame = evapRatePerIter * float(erosionState.speed);
                ImGui::Text("Input:   %.1f dm Regen/Frame (%.2f dm/Iter)", rainPerFrame, rainPerIter);
                ImGui::Text("Output:  %.2f%%/Iter Verdunstung (%.1f%%/Frame)", evapRatePerIter * 100.0f, evapRatePerFrame * 100.0f);
                ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 0.8f),
                    "         Temp-Annahme: N (%.0f°C Mittel, Skala %.0f-%.0f°C)",
                    normToCelsius(avgTemp), Config::TEMP_MIN_C, Config::TEMP_MAX_C);
                ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "         Batch-Size: %d Iter/Frame", erosionState.speed);
                if (erosionState.baseEvaporationRate < 0.001f)
                    ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "[OK] Verdunstung AUS -> Wasser sammelt sich");
                else if (evapRatePerFrame > 0.5f)
                    ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f),
                        "[!] Hohe Rate: %.0f%% pro Frame -> Wasser verschwindet schnell!", evapRatePerFrame * 100.0f);
                else
                    ImGui::TextColored(ImVec4(0.9f, 0.9f, 0.5f, 1.0f),
                        "~ %.1f%% Wasser verdunstet pro Frame", evapRatePerFrame * 100.0f);
                ImGui::EndChild();
                ImGui::Separator();

                
                ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.4f, 1.0f), "EROSIONS-PARAMETER");
                ImGui::SliderFloat("Erosionsstärke (dm)", &erosionState.erosionStrength,
                    Config::Erosion::MIN_EROSION_STRENGTH, Config::Erosion::MAX_EROSION_STRENGTH, "%.1f");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Basis-Erosionsmenge pro Iteration.\n0.5 = sanft | 1.0 = mittel | 2.0 = stark");
                ImGui::SliderFloat("Wasserfluss-Rate", &erosionState.waterFlowRate,
                    Config::Erosion::MIN_WATER_FLOW_RATE, Config::Erosion::MAX_WATER_FLOW_RATE, "%.2f");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Anteil des Wassers, der pro Iteration fließt.\n0.3 = 30%% | 0.5 = 50%% (Standard) | 1.0 = 100%%");
                if (erosionState.useClimateModulation) {
                    ImGui::SliderFloat("Min-Erosion (trocken)", &erosionState.moistureErosionFactor,
                        Config::Erosion::MIN_CLIMATE_FACTOR, Config::Erosion::MAX_MOISTURE_EROSION_FACTOR, "%.2f");
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Minimale Erosion in trockenen Wüsten.\n0.0 = keine | 0.2 = 20%% | 1.0 = volle Erosion");
                }
                ImGui::Spacing();

                
                ImGui::BeginChild("ErosionEffectiveness", ImVec2(0, 85), true, ImGuiWindowFlags_None);
                ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.6f, 1.0f), "EROSIONS-EFFEKTIVITAET (Live)");
                float soilH     = 0.4f;
                float baseEr    = erosionState.erosionStrength / soilH;
                float dryEr     = baseEr * erosionState.moistureErosionFactor;
                float wetEr     = baseEr * 1.0f;
                float riverEr   = wetEr  * 2.0f;
                ImGui::Text("Erosion pro Iteration (Boden/SOIL):");
                ImGui::TextColored(ImVec4(0.9f, 0.7f, 0.5f, 1.0f), "  Wueste (trocken):  %.2f dm", dryEr);
                ImGui::TextColored(ImVec4(0.6f, 0.9f, 0.6f, 1.0f), "  Normal (feucht):   %.2f dm", wetEr);
                ImGui::TextColored(ImVec4(0.5f, 0.7f, 1.0f, 1.0f), "  Fluss  (Wasser):   %.2f dm", riverEr);
                ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 0.8f), "Andere Materialien: Gras ×0.5 | Sand ×1.3 | Stein ×0.6");
                ImGui::EndChild();
                ImGui::Separator();

                
                ImGui::TextColored(ImVec4(0.7f, 0.9f, 1.0f, 1.0f), "SCHNEE-SYSTEM");
                ImGui::SliderFloat("Schnee-Fall-Schwelle",  &erosionState.snowFallThreshold,  0.0f, 1.0f, "%.2f");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Temp < Schwelle -> Niederschlag fällt als Schnee.\n"
                        "Höherer Wert = mehr Fläche wird mit Schnee belegt.\n"
                        "Aktuell: < %.1f °C", normToCelsius(erosionState.snowFallThreshold));
                ImGui::SliderFloat("Schnee-Schmelz-Schwelle", &erosionState.snowMeltThreshold, 0.0f, 1.0f, "%.2f");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Temp > Schwelle -> bestehender Schnee schmilzt zu Wasser.\n"
                        "Zwischen Fall- und Schmelz-Schwelle: Gletscherzone.\n"
                        "Aktuell: > %.1f °C", normToCelsius(erosionState.snowMeltThreshold));
                ImGui::SliderFloat("Schnee-Schmelzrate",    &erosionState.snowMeltRate,       0.001f, 0.5f, "%.3f");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Anteil des Schnees, der pro Iteration schmilzt.\n0.01 = langsam | 0.05 = mittel | 0.15 = schnell");
                ImGui::SliderFloat("Schnee-Mindest-Gefälle", &erosionState.snowCriticalSlope, 0.0f, 0.5f, "%.3f");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Erforderliche Hangneigung (tan) für Schneefluss.\n"
                        "Unterhalb dieser Neigung bleibt Schnee liegen.\n"
                        "0.18 ≈ 10° (Standard) | 0.5 ≈ 26° (nur steile Hänge)");
                ImGui::SliderFloat("Schnee-Max-Flussrate",   &erosionState.snowFlowMaxFraction, 0.0f, 0.2f, "%.3f");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Maximaler Anteil des Schnees, der pro Iteration\nin tiefere Nachbarzellen fließen kann.\n"
                        "0.05 = 5%% (Standard) | 0.2 = schneller Schneeabfluss");
                ImGui::SliderInt("Max. Schneehöhe (dm)", reinterpret_cast<int*>(&erosionState.maxSnowPerTile), 100, 2000);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Obergrenze der Schneehöhe pro Kachel.\n"
                        "Überschüssiger Schnee wird sofort zu Wasser (Lawinen-Drainage).\n"
                        "500 dm = 50 m Schnee (Standard)");
                ImGui::Spacing();

                
                ImGui::BeginChild("SnowInfo", ImVec2(0, 115), true, ImGuiWindowFlags_None);
                ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.6f, 1.0f), "SCHNEE-VERHALTEN");
                float fallC = normToCelsius(erosionState.snowFallThreshold);
                float meltC = normToCelsius(erosionState.snowMeltThreshold);
                ImGui::Text("Schnee fällt:  < %.2f (%.1f °C)", erosionState.snowFallThreshold, fallC);
                ImGui::Text("Gletscherzone: %.2f - %.2f", erosionState.snowFallThreshold, erosionState.snowMeltThreshold);
                ImGui::Text("Schmilzt:      > %.2f (%.1f °C)", erosionState.snowMeltThreshold, meltC);
                ImGui::Text("Flow: Multi-Direction, Gefälle > %.2f (%.1f Grad)",
                    erosionState.snowCriticalSlope,
                    std::atan(erosionState.snowCriticalSlope) * 180.0f / 3.14159f);
                ImGui::Text("Max-Fluss: %.1f%% | Max-Höhe: %u dm",
                    erosionState.snowFlowMaxFraction * 100.0f, erosionState.maxSnowPerTile);
                ImGui::EndChild();
                ImGui::Separator();

                
                if (ImGui::CollapsingHeader("Klima-Integration", ImGuiTreeNodeFlags_None)) {
                    ImGui::Indent();
                    ImGui::TextWrapped("Klima-Maps werden nach Erosion aktualisiert, da Topographie Temperatur/Feuchtigkeit beeinflusst.");
                    ImGui::Spacing();
                    ImGui::Checkbox("Auto-Update Klima", &erosionState.autoUpdateClimate);
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("Klima-Maps nach Erosion neu berechnen.\nTopographie ändert sich -> Klima passt sich an!");
                    erosionSystem.setAutoUpdateClimate(erosionState.autoUpdateClimate);
                    if (erosionState.autoUpdateClimate) {
                        ImGui::SliderInt("Update-Intervall", &erosionState.climateUpdateInterval, 10, 500);
                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip("Alle N Iterationen.\n50 = häufig | 100 = Standard | 500 = selten");
                        erosionSystem.setClimateUpdateInterval(erosionState.climateUpdateInterval);
                    }
                    if (ImGui::Button("Klima neu berechnen", ImVec2(200, 30))) {
                        erosionSystem.updateClimate();
                        updateTerrainMesh(false);
                        std::cout << "Klima manuell neu berechnet\n";
                    }
                    ImGui::Text("Iterationen seit Update: %d", erosionSystem.getIterationsSinceLastUpdate());
                    ImGui::Unindent();
                }

                
                if (ImGui::CollapsingHeader("Manuelle Werkzeuge (Einmalig)", ImGuiTreeNodeFlags_None)) {
                    ImGui::Indent();
                    ImGui::TextColored(ImVec4(0.7f, 0.9f, 1.0f, 1.0f), "Diese Effekte werden EINMALIG ausgeführt (nicht jede Iteration).");
                    ImGui::TextColored(ImVec4(0.7f, 0.9f, 1.0f, 1.0f), "Tastenkürzel: M = Schmelzen | N = Verdunsten");
                    ImGui::Spacing();

                    ImGui::Text("Schneeschmelze (Button)");
                    ImGui::SliderFloat("Schmelzrate (%%)", &erosionState.meltRate, 0.01f, 1.0f, "%.2f");
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Anteil des gesamten Schnees der schmilzt.\n0.1 = 10%% | 0.5 = 50%% | 1.0 = 100%% (alles)");
                    ImGui::Checkbox("Temperatur-abhängig##melt", &erosionState.useTemperatureMelt);
                    if (erosionState.useTemperatureMelt)
                        ImGui::SliderFloat("Temp-Boost##melt", &erosionState.meltBoost, 0.0f, 3.0f, "%.1fx");
                    if (ImGui::Button("Schnee schmelzen (M)", ImVec2(200, 30))) {
                        (void)erosionSystem.meltSnow(erosionState.meltRate, erosionState.useTemperatureMelt, erosionState.meltBoost);
                        erosionSystem.syncLayerMapFromTiles();
                        updateTerrainMesh(true);
                        std::cout << "Schnee geschmolzen: " << (erosionState.meltRate * 100) << "%%\n";
                    }
                    ImGui::Separator();

                    ImGui::Text("Wasser-Verdunstung (Button)");
                    ImGui::Checkbox("Relativ (statt absolut)", &erosionState.useRelativeEvaporation);
                    if (erosionState.useRelativeEvaporation) {
                        ImGui::SliderFloat("Rate (%%)", &erosionState.evaporationAmount, 0.01f, 1.0f, "%.2f");
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Prozent des vorhandenen Wassers.\n0.1 = 10%% | 0.5 = 50%%");
                    } else {
                        ImGui::SliderFloat("Menge (dm)", &erosionState.evaporationAmount, 1.0f, 50.0f, "%.0f");
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Absolute Menge in Dezimeter.\n10 dm | 25 dm | 50 dm");
                    }
                    ImGui::Checkbox("Temperatur-abhängig##evap", &erosionState.useTemperatureEvap);
                    if (erosionState.useTemperatureEvap)
                        ImGui::SliderFloat("Temp-Boost##evap", &erosionState.evapBoost, 0.0f, 3.0f, "%.1fx");
                    if (ImGui::Button("Wasser verdunsten (N)", ImVec2(200, 30))) {
                        (void)erosionSystem.evaporateWater(erosionState.evaporationAmount,
                            erosionState.useRelativeEvaporation, erosionState.useTemperatureEvap, erosionState.evapBoost);
                        erosionSystem.syncLayerMapFromTiles();
                        updateTerrainMesh(true);
                        std::cout << "Wasser verdunstet\n";
                    }
                    ImGui::Spacing();
                    if (ImGui::Button("Beide Effekte", ImVec2(150, 30))) {
                        erosionSystem.applyEnvironmentEffects(true, true, erosionState.meltRate, erosionState.evaporationAmount);
                        erosionSystem.syncLayerMapFromTiles();
                        updateTerrainMesh(true);
                        std::cout << "Schmelze + Verdunstung angewendet\n";
                    }
                    ImGui::Unindent();
                }

                
                if (ImGui::CollapsingHeader("Performance-Einstellungen", ImGuiTreeNodeFlags_None)) {
                    ImGui::Indent();
                    ImGui::TextWrapped("Reduziere Update-Frequenzen für bessere Performance bei großen Terrains.");
                    ImGui::Spacing();
                    ImGui::SliderInt("Topographie-Update (Iter)", &erosionState.topoInterval, 1, 100);
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Slope/Aspect alle N Iterationen.\n1 = präzise | 10 = Standard | 30+ = Performance");
                    ImGui::Spacing();
                    ImGui::Separator();
                    ImGui::Text("Mesh-Update (Visualisierung):");
                    ImGui::Checkbox("An Geschwindigkeit gekoppelt", &erosionState.coupleMeshToSpeed);
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip(
                            "AN: Mesh-Update = Geschwindigkeit (flüssige Animation)\n"
                            "AUS: Manuell einstellbar (Performance-Optimierung)");
                    if (erosionState.coupleMeshToSpeed) {
                        ImGui::BeginDisabled();
                        int coupled = erosionState.speed;
                        ImGui::SliderInt("Mesh-Update (Auto)", &coupled, 1, 100);
                        ImGui::EndDisabled();
                        ImGui::TextColored(ImVec4(0.7f, 0.9f, 1.0f, 1.0f),
                            "Aktuell: Alle %d Iterationen (= Geschwindigkeit)", erosionState.speed);
                    } else {
                        ImGui::SliderInt("Mesh-Update (Iter)", &erosionState.meshInterval, 1, 30);
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Visualisierung alle N Iterationen.\n1 = flüssig");
                    }
                    ImGui::Unindent();
                }

                
                if (ImGui::CollapsingHeader("Erweiterte Erosions-Parameter", ImGuiTreeNodeFlags_None)) {
                    ImGui::Indent();
                    ImGui::TextWrapped("Interne Shader-Parameter für erfahrene Nutzer. Änderungen wirken sofort.");
                    ImGui::Spacing();
                    ImGui::SliderFloat("Depositions-Gefälle", &erosionState.depositionSlope, 0.0f, 0.5f, "%.3f");
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip(
                            "Mindest-Hangneigung (tan) für Material-Transport.\n"
                            "Unterhalb wird Sediment abgelagert statt weitertransportiert.\n"
                            "0.1 ≈ 6° (Standard) | 0.0 = immer Transport");
                    ImGui::SliderFloat("Wasser-Boost Grenzwert (dm)", &erosionState.waterErosionBoostThreshold, 1.0f, 100.0f, "%.1f");
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip(
                            "Ab dieser Wassertiefe (dm) steigt die Erosionskraft.\n"
                            "20 dm = 2 m Wassertiefe (Standard) | 1 dm = immer Vollboost");
                    ImGui::SliderFloat("Wasser-Boost Faktor", &erosionState.waterErosionMaxBoost, 1.0f, 5.0f, "%.1fx");
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip(
                            "Maximaler Erosions-Verstärkungsfaktor bei tiefen Gewässern.\n"
                            "2.0 = doppelte Erosion bei Grenzwert-Wassertiefe (Standard)");
                    ImGui::Spacing();
                    if (ImGui::Button("Erweiterte Parameter zurücksetzen", ImVec2(240, 25))) {
                        erosionState.depositionSlope            = Config::Erosion::DEPOSITION_SLOPE;
                        erosionState.waterErosionBoostThreshold = Config::Erosion::WATER_EROSION_BOOST_THRESHOLD;
                        erosionState.waterErosionMaxBoost       = Config::Erosion::WATER_EROSION_MAX_BOOST;
                    }
                    ImGui::Unindent();
                }

                ImGui::Separator();
                ImGui::Spacing();

                if (ImGui::Button("Alle Erosions-Parameter zuruecksetzen", ImVec2(280, 30))) {
                    erosionState.rainAmount              = Config::Erosion::DEFAULT_RAIN_AMOUNT;
                    erosionState.evaporationAmount       = Config::Erosion::DEFAULT_EVAPORATION_AMOUNT;
                    erosionState.meltRate                = Config::Erosion::DEFAULT_MELT_RATE;
                    erosionState.moistureErosionFactor   = Config::Erosion::DEFAULT_MOISTURE_EROSION_FACTOR;
                    erosionState.tempEvaporationFactor   = Config::Erosion::DEFAULT_TEMP_EVAPORATION_FACTOR;
                    erosionState.baseEvaporationRate     = Config::Erosion::DEFAULT_BASE_EVAPORATION;
                    erosionState.snowFallThreshold       = Config::Erosion::DEFAULT_SNOW_FALL_THRESHOLD;
                    erosionState.snowMeltThreshold       = Config::Erosion::DEFAULT_SNOW_MELT_THRESHOLD;
                    erosionState.snowMeltRate            = Config::Erosion::DEFAULT_SNOW_MELT_RATE;
                    erosionState.snowCriticalSlope       = Config::Erosion::DEFAULT_SNOW_CRITICAL_SLOPE;
                    erosionState.snowFlowMaxFraction     = Config::Erosion::DEFAULT_SNOW_FLOW_MAX_FRACTION;
                    erosionState.maxSnowPerTile          = Config::Erosion::DEFAULT_MAX_SNOW_PER_TILE;
                    erosionState.depositionSlope            = Config::Erosion::DEPOSITION_SLOPE;
                    erosionState.waterErosionBoostThreshold = Config::Erosion::WATER_EROSION_BOOST_THRESHOLD;
                    erosionState.waterErosionMaxBoost       = Config::Erosion::WATER_EROSION_MAX_BOOST;
                    erosionState.erosionStrength         = Config::Erosion::DEFAULT_EROSION_STRENGTH;
                    erosionState.waterFlowRate           = Config::Erosion::DEFAULT_WATER_FLOW_RATE;
                    erosionState.rainInterval            = Config::Erosion::DEFAULT_RAIN_INTERVAL;
                    erosionState.topoInterval            = Config::Erosion::DEFAULT_TOPO_INTERVAL;
                    erosionState.meshInterval            = Config::Erosion::DEFAULT_MESH_INTERVAL;
                    erosionState.coupleMeshToSpeed       = true;
                    erosionState.autoUpdateClimate       = Config::Erosion::DEFAULT_AUTO_UPDATE_CLIMATE;
                    erosionState.climateUpdateInterval   = Config::Erosion::DEFAULT_CLIMATE_UPDATE_INTERVAL;
                    erosionState.speed                   = Config::Visualization::DEFAULT_EROSION_SPEED;
                    erosionState.useClimateModulation    = true;
                    erosionState.flowMethod              = AppState::FLOW_D8;
                    std::cout << "OK Alle Erosions-Parameter auf Defaults zurückgesetzt\n";
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Setzt ALLE Erosions-Parameter auf config.h Defaults zurück");

                ImGui::Separator();
                ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 0.9f),
                    "Tipp: Starte mit Basis-Verdunstung 0.0 fuer ausgepragte Fluesse!");

                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::End();

        
        
        
        if (saveDialog.showDialog)
            ImGui::OpenPopup("Datei überschreiben?");

        if (ImGui::BeginPopupModal("Datei überschreiben?", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Die Datei '%s' existiert bereits!", saveDialog.filename);
            ImGui::Separator();

            if (ImGui::Button("Überschreiben", ImVec2(150, 30))) {
                ctx_.saveFile(saveDialog.filename);
                saveDialog.showDialog = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Neue Datei", ImVec2(150, 30))) {
                std::string baseName = "terrain_layermap";
                std::string ext = ".dat";
                int counter = 1;
                std::string newName;
                do {
                    newName = baseName + " (" + std::to_string(counter) + ")" + ext;
                    std::ifstream tf(newName);
                    if (!tf.good()) break;
                    counter++;
                } while (counter < 1000);
                ctx_.saveFile(newName.c_str());
                saveDialog.showDialog = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Abbrechen", ImVec2(150, 30))) {
                saveDialog.showDialog = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }

private:
    AppContext& ctx_;
};
