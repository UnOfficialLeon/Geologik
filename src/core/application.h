// Hauptklasse der Anwendung.
//
// Verantwortlich für:
//   - SDL2-Fenster und OpenGL-Kontext-Lebenszyklus
//   - Terrain-Generierung und -Neuladung
//   - Erosions-Update-Loop (GPU-seitig via ErosionSystem)
//   - Event-Handling (Tastatur, Maus)
//   - ImGui-UI-Integration
//   - Render-Loop
//
// Der AppContext aggregiert alle Zustandszeiger und wird an UserInterface
// weitergegeben, damit die UI direkt Parameter ändern kann.
#pragma once

#include "config.h"
#include "application_state.h"
#include "param_conversion.h"
#include "terrain_utils.h"
#include "layer_map.h"
#include "../terrain/geologik_generator.h"
#include "../terrain/geologik_config.h"
#include "../terrain/erosion_system.h"
#include "../rendering/vertexpool.h"
#include "../rendering/renderer.h"
#include "../ui/user_interface.h"
#include "../shaders/shader_manager.h"

#include <SDL2/SDL.h>
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>
#include <imgui_impl_sdl2.h>
#include <imgui_impl_opengl3.h>

#include <iostream>
#include <string>
#include <fstream>
#include <functional>

class Application {
public:
    Application()
        : window_(nullptr), glContext_(nullptr)
        , sdlInitialized_(false), running_(false), needsRegeneration_(false)
        , geologikGenerator_(12345)  // Seed wird nach initializeTerrain() überschrieben
        , layerMapPtr_(nullptr)
        , minHeight_(0.0f), maxHeight_(0.0f)
        , autoScaleValue_(0.01f), useAutoScale_(true)
        , rainCounter_(0), topoCounter_(0), meshCounter_(0)
        , ui_(appContext_)
    {}

    ~Application() { cleanup(); }

    // Initialisiert SDL, OpenGL, GLEW, ImGui sowie Terrain und Erosionssystem.
    bool initialize() {
        if (!initSDLOpenGL()) return false;
        if (!renderer_.initialize()) {
            std::cerr << "✗ Renderer-Initialisierung fehlgeschlagen!\n";
            return false;
        }
        initializeTerrain();
        buildAppContext();
        std::cout << "✓ Application bereit\n";
        return true;
    }

    // Startet die Hauptschleife: Events -> Update -> Render.
    void run() {
        running_ = true;
        while (running_) {
            handleEvents();
            update();
            renderFrame();
        }
    }

private:
    // --- Fenster & Kontext ---
    SDL_Window*   window_;
    SDL_GLContext glContext_;
    bool          sdlInitialized_;

    // --- Steuerfluss ---
    bool running_;
    bool needsRegeneration_;  // Gesetzt von der UI; löst Neugeneration am Anfang des nächsten Frames aus

    // --- Anwendungszustand ---
    AppState::TerrainGenParams       terrainParams_;
    const AppState::TerrainGenParams originalDefaults_;  // Unveränderte Standardwerte zum Zurücksetzen
    AppState::ErosionState           erosionState_;
    AppState::VisualizationState     visState_;
    AppState::CameraState            cameraState_;
    AppState::SaveDialogState        saveDialog_;
    AppState::LoadDialogState        loadDialog_;

    GeologikGenerator  geologikGenerator_;
    LayerMap*          layerMapPtr_;
    VertexPool         vertexPool_;
    ErosionSystem      erosionSystem_;
    Renderer           renderer_;

    
    float minHeight_, maxHeight_;
    float autoScaleValue_;
    bool  useAutoScale_;

    // --- Update-Intervall-Zähler (Zählen Erosionsiterationen seit letztem Event) ---
    int rainCounter_, topoCounter_, meshCounter_;

    // --- UI ---
    AppContext    appContext_;  // Aggregat aller Zustandszeiger für den UI-Zugriff
    UserInterface ui_;

    
    
    

    bool initSDLOpenGL() {
        if (SDL_Init(SDL_INIT_VIDEO) < 0) {
            std::cerr << "SDL Init fehlgeschlagen: " << SDL_GetError() << "\n";
            return false;
        }
        sdlInitialized_ = true;

        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, Config::OpenGL::MAJOR_VERSION);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, Config::OpenGL::MINOR_VERSION);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

        window_ = SDL_CreateWindow(
            Config::Window::TITLE,
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
            Config::Window::WIDTH, Config::Window::HEIGHT,
            SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN
        );
        if (!window_) {
            std::cerr << "Fenster erstellen fehlgeschlagen: " << SDL_GetError() << "\n";
            SDL_Quit(); return false;
        }

        glContext_ = SDL_GL_CreateContext(window_);
        if (!glContext_) {
            std::cerr << "OpenGL Kontext erstellen fehlgeschlagen: " << SDL_GetError() << "\n";
            SDL_DestroyWindow(window_); SDL_Quit(); return false;
        }

        SDL_GL_MakeCurrent(window_, glContext_);
        SDL_GL_SetSwapInterval(1);

        glewExperimental = GL_TRUE;
        if (glewInit() != GLEW_OK) {
            std::cerr << "GLEW Init fehlgeschlagen!\n";
            SDL_GL_DeleteContext(glContext_);
            SDL_DestroyWindow(window_); SDL_Quit(); return false;
        }

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGui::GetIO();
        ImGui_ImplSDL2_InitForOpenGL(window_, glContext_);
        ImGui_ImplOpenGL3_Init(Config::OpenGL::GLSL_VERSION);
        ImGui::StyleColorsDark();

        glEnable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glClearColor(
            Config::Rendering::CLEAR_COLOR_R,
            Config::Rendering::CLEAR_COLOR_G,
            Config::Rendering::CLEAR_COLOR_B,
            Config::Rendering::CLEAR_COLOR_A
        );

        std::cout << "✓ SDL, OpenGL und ImGui initialisiert\n";
        return true;
    }

    void initializeTerrain() {
        std::cout << "\nGeneriere Terrain...\n";
        applyTerrainParamsToConfig(terrainParams_);  // UI-Parameter in GeologikConfig schreiben
        geologikGenerator_ = GeologikGenerator(terrainParams_.seed);
        geologikGenerator_.generate(terrainParams_.width, terrainParams_.height);
        layerMapPtr_ = &geologikGenerator_.getLayerMap();

        auto dim = layerMapPtr_->getDimensions();
        terrainParams_.width  = dim.x;
        terrainParams_.height = dim.y;
        std::cout << "Terrain-Dimensionen: " << dim.x << "x" << dim.y << "\n";

        vertexPool_.cleanup();  // Altes Mesh freigebem bevor neues erstellt wird
        vertexPool_.init(dim.x, dim.y);

        std::cout << "Initialisiere GPU-Erosionssystem...\n";
        if (!erosionSystem_.initialize(layerMapPtr_)) {
            std::cerr << "\u2717 GPU-Erosionssystem-Initialisierung fehlgeschlagen!\n";
        }
        erosionSystem_.setGenerator(&geologikGenerator_);
        erosionSystem_.setClimateMaps(
            geologikGenerator_.getEffectiveMoistureMap(),
            geologikGenerator_.getEffectiveTemperatureMap()
        );

        auto hr = TerrainUtils::calculateHeightRange(*layerMapPtr_);
        minHeight_ = hr.min;
        maxHeight_ = hr.max;

        autoScaleValue_      = TerrainUtils::calculateAutoScale(dim.x, dim.y);
        visState_.currentScale = autoScaleValue_;

        cameraState_.distance = TerrainUtils::calculateCameraDistance(dim.x, dim.y);

        updateTerrainMesh(false);  // Initiales Mesh aufbauen

        rainCounter_ = topoCounter_ = meshCounter_ = 0;
        std::cout << "✓ Terrain bereit. Höhen: " << minHeight_ << " – " << maxHeight_ << " dm\n";
    }

    void buildAppContext() {
        appContext_.terrainParams    = &terrainParams_;
        appContext_.originalDefaults = &originalDefaults_;
        appContext_.erosionState     = &erosionState_;
        appContext_.visState         = &visState_;
        appContext_.cameraState      = &cameraState_;
        appContext_.saveDialog       = &saveDialog_;
        appContext_.loadDialog       = &loadDialog_;
        appContext_.generator        = &geologikGenerator_;
        appContext_.erosionSystem    = &erosionSystem_;
        appContext_.vertexPool       = &vertexPool_;
        appContext_.layerMap         = &layerMapPtr_;
        appContext_.minHeight        = &minHeight_;
        appContext_.maxHeight        = &maxHeight_;
        appContext_.autoScaleValue   = &autoScaleValue_;
        appContext_.useAutoScale     = &useAutoScale_;
        appContext_.regenerating     = &needsRegeneration_;
        appContext_.updateTerrainMesh = [this](bool n){ updateTerrainMesh(n); };
        appContext_.saveFile  = [this](const char* f){ saveFile(f); };
        appContext_.loadFile  = [this](const char* f){ return loadFile(f); };
    }

    // Aktualisiert das CPU-Vertex-Mesh aus dem LayerMap und lädt es zur GPU hoch.
    // Der Parameter (unused) existiert für zukünftige inkrementelle Updates.
    void updateTerrainMesh(bool  = false) {
        layerMapPtr_->updateAllVertices(
            vertexPool_,
            visState_.currentScale,
            visState_.currentSlice * visState_.currentScale,
            visState_.layerVisible,
            false,
            static_cast<int>(visState_.vizMode),
            &geologikGenerator_.getMoistureMap(),
            &geologikGenerator_.getTemperatureMap(),
            &geologikGenerator_.getEffectiveMoistureMap(),
            &geologikGenerator_.getEffectiveTemperatureMap(),
            &geologikGenerator_.getSlopeMap(),
            &geologikGenerator_.getAspectMap(),
            &geologikGenerator_.getWindDirectionMap(),
            visState_.autoNormalizeMoisture,
            visState_.autoNormalizeTemperature,
            visState_.autoNormalizeMoistureEff,
            visState_.autoNormalizeTemperatureEff,
            visState_.autoNormalizeSlope
        );
        vertexPool_.updateGPU();
    }

    
    
    

    void saveFile(const char* filename) {
        if (layerMapPtr_->saveToFile(filename)) {
            std::cout << "✓ LayerMap gespeichert: " << filename << "\n";
        } else {
            std::cout << "✗ FEHLER beim Speichern!\n";
        }
    }

    bool loadFile(const char* filename) {
        if (!layerMapPtr_->loadFromFile(filename)) {
            std::cout << "✗ FEHLER beim Laden der Datei!\n";
            return false;
        }
        std::cout << "✓ LayerMap geladen: " << filename << "\n";

        updateTerrainMesh(true);

        erosionSystem_.destroy();
        if (!erosionSystem_.initialize(layerMapPtr_)) {
            std::cerr << "\u2717 GPU-Erosionssystem-Neuinitialisierung fehlgeschlagen!\n";
        }
        erosionSystem_.setGenerator(&geologikGenerator_);

        auto hr = TerrainUtils::calculateHeightRange(*layerMapPtr_);
        minHeight_ = hr.min;
        maxHeight_ = hr.max;

        if (visState_.sliceEnabled) {
            visState_.currentSlice = maxHeight_ * 0.5f;
            updateTerrainMesh(false);
        }

        erosionState_.iterations = 0;
        erosionState_.running    = false;
        rainCounter_ = topoCounter_ = meshCounter_ = 0;
        std::cout << "✓ Höhen-Bereich: " << minHeight_ << " – " << maxHeight_ << " dm\n";
        return true;
    }

    // Verarbeitet SDL-Events und leitet Kamera- und Keyboard-Events weiter.
    // ImGui-Events werden vorrangig behandelt – Kamera reagiert nicht wenn ImGui aktiv ist.
    void handleEvents() {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);

            switch (event.type) {
                case SDL_QUIT:
                    running_ = false;
                    break;

                case SDL_KEYDOWN:
                    if (ImGui::GetIO().WantCaptureKeyboard) break;
                    handleKeyDown(event.key.keysym.sym);
                    break;

                case SDL_MOUSEBUTTONDOWN:
                    if (event.button.button == SDL_BUTTON_LEFT && !ImGui::GetIO().WantCaptureMouse)
                        cameraState_.mousePressed = true;
                    break;

                case SDL_MOUSEBUTTONUP:
                    if (event.button.button == SDL_BUTTON_LEFT)
                        cameraState_.mousePressed = false;
                    break;

                case SDL_MOUSEMOTION:
                    if (cameraState_.mousePressed && !ImGui::GetIO().WantCaptureMouse) {
                        cameraState_.angleY += event.motion.xrel * 0.5f;
                        cameraState_.angleX += event.motion.yrel * 0.5f;
                        cameraState_.angleX  = glm::clamp(cameraState_.angleX, -89.0f, 89.0f);
                    }
                    break;

                case SDL_MOUSEWHEEL:
                    if (!ImGui::GetIO().WantCaptureMouse) {
                        cameraState_.distance -= event.wheel.y * 10.0f;
                        cameraState_.distance  = glm::clamp(cameraState_.distance,
                            Config::Camera::MIN_DISTANCE, Config::Camera::MAX_DISTANCE);
                    }
                    break;
            }
        }
    }

    void handleKeyDown(SDL_Keycode key) {
        switch (key) {
            case SDLK_ESCAPE:
                running_ = false;
                break;
            case SDLK_s:
                visState_.sliceEnabled = !visState_.sliceEnabled;
                visState_.currentSlice  = visState_.sliceEnabled ? maxHeight_ * 0.5f : 999999.0f;
                updateTerrainMesh(false);
                std::cout << "SLICE: " << (visState_.sliceEnabled ? "AN" : "AUS") << "\n";
                break;
            case SDLK_w:
                visState_.wireframe = !visState_.wireframe;
                glPolygonMode(GL_FRONT_AND_BACK, visState_.wireframe ? GL_LINE : GL_FILL);
                std::cout << "Wireframe: " << (visState_.wireframe ? "AN" : "AUS") << "\n";
                break;
            case SDLK_UP:    cameraState_.offsetZ -= Config::Camera::OFFSET_STEP; break;
            case SDLK_DOWN:  cameraState_.offsetZ += Config::Camera::OFFSET_STEP; break;
            case SDLK_LEFT:  cameraState_.offsetX -= Config::Camera::OFFSET_STEP; break;
            case SDLK_RIGHT: cameraState_.offsetX += Config::Camera::OFFSET_STEP; break;
            case SDLK_p:
                (void)erosionSystem_.addRain(erosionState_.rainAmount, 0,
                    erosionState_.snowFallThreshold,
                    erosionState_.snowMeltRate,
                    erosionState_.snowMeltThreshold);
                erosionSystem_.syncLayerMapFromTiles();
                updateTerrainMesh(false);
                std::cout << "Regen hinzugefügt: " << erosionState_.rainAmount << " Einheiten\n";
                break;
            case SDLK_m:
                (void)erosionSystem_.meltSnow(
                    Config::Erosion::DEFAULT_MANUAL_MELT_RATE,
                    erosionState_.useTemperatureMelt,
                    erosionState_.meltBoost);
                erosionSystem_.syncLayerMapFromTiles();
                updateTerrainMesh(true);
                std::cout << "Schnee geschmolzen (M): "
                          << int(Config::Erosion::DEFAULT_MANUAL_MELT_RATE * 100) << "%%\n";
                break;
            case SDLK_n:
                (void)erosionSystem_.evaporateWater(
                    Config::Erosion::DEFAULT_MANUAL_EVAP_AMOUNT,
                    false,
                    erosionState_.useTemperatureEvap,
                    erosionState_.evapBoost);
                erosionSystem_.syncLayerMapFromTiles();
                updateTerrainMesh(true);
                std::cout << "Wasser verdunstet (N): "
                          << Config::Erosion::DEFAULT_MANUAL_EVAP_AMOUNT << "dm\n";
                break;
            case SDLK_SPACE:
                // Leertaste: Simulation starten / stoppen
                erosionState_.running = !erosionState_.running;
                std::cout << "Simulation " << (erosionState_.running ? "gestartet" : "gestoppt") << " (Leertaste)\n";
                break;
        }
    }

    
    
    

    // Update-Logik: needsRegeneration prüfen, Erosionsiterationen ausführen,
    // Intervall-gestürzte Topo-/Mesh-Aktualisierungen, dann UI rendern.
    void update() {
        
        if (needsRegeneration_) {
            needsRegeneration_ = false;
            initializeTerrain();
            // AppContext muss nach Neuinitialisierung neu gebaut werden (Zeiger könnten sich geändert haben).
            buildAppContext();
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        
        if (erosionState_.running) {
            int iterations = erosionState_.speed;

            // Regen nicht jede Iteration, sondern alle rainInterval Schritte.
            if (erosionState_.rainInterval > 0) {
                rainCounter_ += iterations;
                if (rainCounter_ >= erosionState_.rainInterval) {
                    int events = rainCounter_ / erosionState_.rainInterval;
                    for (int i = 0; i < events; ++i) {
                        (void)erosionSystem_.addRain(
                            erosionState_.rainAmount, 0,
                            erosionState_.snowFallThreshold,
                            erosionState_.snowMeltRate,
                            erosionState_.snowMeltThreshold);
                    }
                    rainCounter_ %= erosionState_.rainInterval;
                }
            }

            
            erosionSystem_.snowCriticalSlope          = erosionState_.snowCriticalSlope;
            erosionSystem_.snowFlowMaxFraction        = erosionState_.snowFlowMaxFraction;
            erosionSystem_.maxSnowPerTile             = static_cast<uint32_t>(erosionState_.maxSnowPerTile);
            erosionSystem_.snowDensityRatio           = erosionState_.snowDensityRatio;
            erosionSystem_.depositionSlope            = erosionState_.depositionSlope;
            erosionSystem_.waterErosionBoostThreshold = erosionState_.waterErosionBoostThreshold;
            erosionSystem_.waterErosionMaxBoost       = erosionState_.waterErosionMaxBoost;

            (void)erosionSystem_.step(iterations,
                static_cast<int>(erosionState_.flowMethod),
                erosionState_.useClimateModulation,
                erosionState_.moistureErosionFactor,
                erosionState_.tempEvaporationFactor,
                erosionState_.baseEvaporationRate,
                erosionState_.erosionStrength,
                erosionState_.waterFlowRate,
                erosionState_.snowMeltThreshold,
                erosionState_.snowMeltRate);
            erosionState_.iterations += iterations;

            topoCounter_ += iterations;
            meshCounter_  += iterations;

            bool needsRebuild = (topoCounter_ >= erosionState_.topoInterval) ||
                                (meshCounter_  >= (erosionState_.coupleMeshToSpeed
                                    ? erosionState_.speed : erosionState_.meshInterval));
            if (needsRebuild)
                erosionSystem_.syncLayerMapFromTiles();

            if (topoCounter_ >= erosionState_.topoInterval) {
                geologikGenerator_.updateTopographicMaps();
                topoCounter_ -= erosionState_.topoInterval;
            }

            int effectiveMeshInterval = erosionState_.coupleMeshToSpeed
                ? erosionState_.speed : erosionState_.meshInterval;
            if (meshCounter_ >= effectiveMeshInterval) {
                updateTerrainMesh(true);
                meshCounter_ = 0;
            }
        }

        
        ui_.render();
        ImGui::Render();
    }

    
    
    

    void renderFrame() {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        renderer_.render(vertexPool_, cameraState_, visState_, minHeight_, maxHeight_);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window_);
    }

    
    
    

    void cleanup() {
        erosionSystem_.destroy();
        vertexPool_.cleanup();
        renderer_.cleanup();

        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplSDL2_Shutdown();
        ImGui::DestroyContext();

        if (glContext_) { SDL_GL_DeleteContext(glContext_); glContext_ = nullptr; }
        if (window_)    { SDL_DestroyWindow(window_);       window_    = nullptr; }
        if (sdlInitialized_) { SDL_Quit(); sdlInitialized_ = false; }

        std::cout << "\n✓ Programm beendet\n";
    }
};
