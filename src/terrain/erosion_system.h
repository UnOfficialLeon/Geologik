// GPU-basiertes hydraulisches Erosionssystem.
//
// Verwaltet drei GPU-Puffer im Double-Buffering-Muster (A, B, Mid):
//   - A/B: Ping-Pong-Puffer für Erosions-Iterationen
//   - Mid: Zwischenpuffer für Schnee-Pass (snow.comp liest und schreibt separat)
//
// Pro Simulation-Schritt (step()):
//   1. [optional] snow.comp    – Schnee-Redistribution und Schmelze
//   2. erosion.comp            – Wasserfluss und Materialerosion
//
// addRain() und Melt/Evap-Methoden laufen als eigenständige Compute-Passes.
// syncLayerMapFromTiles() überträgt die GPU-Daten zurück in die CPU-LayerMap.
#pragma once

#include "../core/layer_map.h"
#include "../core/config.h"
#include "../rendering/gpu_buffer.h"
#include "../../shaders/shader_manager.h"
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <chrono>

class GeologikGenerator;

// Repräsentiert eine Terrain-Kachel auf der GPU.
// heights[4]: 4 x uint32, jeweils 2 x uint16 gepackt (low = gerader Layer-Index, high = ungerader).
// Layer-Mapping: 0=Schnee(lo), 1=Wasser(hi), 2=Gras(lo), 3=Boden(hi),
//               4=Sand(lo), 5=Kalk(hi), 6=Stein(lo), 7=Grundgestein(hi)
struct GPUTile {
    uint32_t heights[4];
    
    GPUTile() {
        heights[0] = heights[1] = heights[2] = heights[3] = 0;
    }
    
    
    void setHeight(int terrainType, uint16_t height) {
        int idx = terrainType / 2;
        if (terrainType & 1) {
            
            heights[idx] = (heights[idx] & 0xFFFF) | (uint32_t(height) << 16);
        } else {
            
            heights[idx] = (heights[idx] & 0xFFFF0000) | uint32_t(height);
        }
    }
    
    
    uint16_t getHeight(int terrainType) const {
        int idx = terrainType / 2;
        if (terrainType & 1) {
            return uint16_t(heights[idx] >> 16);
        } else {
            return uint16_t(heights[idx] & 0xFFFF);
        }
    }
    
    
    uint32_t getTotalHeight() const {
        uint32_t total = 0;
        for (int i = 0; i < 4; i++) {
            total += (heights[i] & 0xFFFF);
            total += (heights[i] >> 16);
        }
        return total;
    }
};

class ErosionSystem {
private:
    LayerMap* layermap = nullptr;
    GeologikGenerator* generator = nullptr;
    
    // Double-Buffering: A und B wechseln pro Iteration (ping-pong).
    // Mid ist ein temporärer Read-Buffer für den Schnee-Pass.
    GPUBuffer gpuBufferA;
    GPUBuffer gpuBufferB;
    GPUBuffer gpuBufferMid;
    bool useBufferA = true;  // Zeigt, welcher Puffer gerade der schreibende ist
    
    
    GPUBuffer moistureBuffer;
    GPUBuffer temperatureBuffer;
    bool climateDataLoaded = false;
    
    
    GLuint erosionShader = 0;     // Hydraulische Erosion und Wasserfluss
    GLuint snowShader = 0;        // Schnee-Redistribution und Schmelze
    GLuint environmentShader = 0; // Schneeschmelze und Wasserverdunstung (Umwelt-Pass)
    GLuint rainShader = 0;        // Niederschlags-Dispatch (Regen oder Schneefall)
    GLuint copyShader = 0;        // Puffer-Kopie für Double-Buffering-Initialisierung

    
    struct { GLint width, useClimate, snowMeltThreshold, snowMeltRate,
                   snowCriticalSlope, maxSnowPerTile, snowFlowMaxFraction, snowDensityRatio; } uSnow;
    struct { GLint width, useClimate, moistureErosionFactor, tempEvaporationFactor,
                   baseEvaporationRate, flowMethod, erosionStrength, waterFlowRate,
                   depositionSlope, waterErosionBoostThreshold, waterErosionMaxBoost,
                   waterFlowHeightDivisor; } uErosion;
    struct { GLint width, hashValue, rainAmount, useClimate, snowFallThreshold,
                   snowMeltThreshold, snowMeltRate, rainRandomBase, rainRandomRange,
                   snowDensityRatio; } uRain;
    struct { GLint elementCount; } uCopy;
    
    
    std::vector<GPUTile> tiles;
    int width = 0;
    int height = 0;
    
    
    bool autoUpdateClimate = false;
    int climateUpdateInterval = 100;
    int iterationsSinceLastUpdate = 0;
    
    
    bool snowPresent = false;

    bool gpuInitialized = false;
    
public:
    
    float snowCriticalSlope   = Config::Erosion::DEFAULT_SNOW_CRITICAL_SLOPE;
    float snowFlowMaxFraction = Config::Erosion::DEFAULT_SNOW_FLOW_MAX_FRACTION;
    uint32_t maxSnowPerTile   = Config::Erosion::DEFAULT_MAX_SNOW_PER_TILE;
    float snowDensityRatio    = Config::Erosion::SNOW_DENSITY_RATIO;

    
    float depositionSlope            = Config::Erosion::DEPOSITION_SLOPE;
    float waterErosionBoostThreshold = Config::Erosion::WATER_EROSION_BOOST_THRESHOLD;
    float waterErosionMaxBoost       = Config::Erosion::WATER_EROSION_MAX_BOOST;

    
    [[nodiscard]] bool isGpuInitialized() const { return gpuInitialized; }

    ErosionSystem() {}
    
    ~ErosionSystem() {
        destroy();
    }
    
    
    
    [[nodiscard]] bool initialize(LayerMap* lmap) {
        
        
        if (gpuInitialized) {
            destroy();
        }
        layermap = lmap;
        auto dim = layermap->getDimensions();
        width = dim.x;
        height = dim.y;
        
        std::cout << "Initialisiere GPU-basiertes Erosionssystem: " << width << "x" << height << " tiles\n";
        
        
        tiles.clear();
        tiles.resize(width * height);
        
        syncFromLayerMap();
        
        
        std::cout << "Lade Erosion Compute Shader...\n";
        
        erosionShader = ShaderManager::createComputeShaderFromFile("shaders/erosion.comp");
        snowShader = ShaderManager::createComputeShaderFromFile("shaders/snow.comp");
        environmentShader = ShaderManager::createComputeShaderFromFile("shaders/environment.comp");
        rainShader = ShaderManager::createComputeShaderFromFile("shaders/rain.comp");
        copyShader = ShaderManager::createComputeShaderFromFile("shaders/copy.comp");
        
        if (!erosionShader || !snowShader || !environmentShader || !rainShader || !copyShader) {
            std::cerr << "FEHLER: Konnte Compute Shader nicht laden!\n";
            return false;
        }
        
        std::cout << "✓ Compute Shader geladen\n";
        
        
        std::cout << "Erstelle GPU Buffer (Double Buffering + Mid)...\n";
        gpuBufferA.create(tiles.data(), tiles.size());
        gpuBufferB.create(tiles.data(), tiles.size());
        gpuBufferMid.create(tiles.data(), tiles.size());
        useBufferA = true;
        
        gpuInitialized = true;
        std::cout << "✓ GPU-basiertes Erosionssystem initialisiert\n";
        
        uCopy.elementCount             = glGetUniformLocation(copyShader,    "elementCount");
        uSnow.width                    = glGetUniformLocation(snowShader,    "width");
        uSnow.useClimate               = glGetUniformLocation(snowShader,    "useClimate");
        uSnow.snowMeltThreshold        = glGetUniformLocation(snowShader,    "snowMeltThreshold");
        uSnow.snowMeltRate             = glGetUniformLocation(snowShader,    "snowMeltRate");
        uSnow.snowCriticalSlope        = glGetUniformLocation(snowShader,    "snowCriticalSlope");
        uSnow.maxSnowPerTile           = glGetUniformLocation(snowShader,    "maxSnowPerTile");
        uSnow.snowFlowMaxFraction      = glGetUniformLocation(snowShader,    "snowFlowMaxFraction");
        uSnow.snowDensityRatio         = glGetUniformLocation(snowShader,    "snowDensityRatio");
        uErosion.width                 = glGetUniformLocation(erosionShader, "width");
        uErosion.useClimate            = glGetUniformLocation(erosionShader, "useClimate");
        uErosion.moistureErosionFactor = glGetUniformLocation(erosionShader, "moistureErosionFactor");
        uErosion.tempEvaporationFactor = glGetUniformLocation(erosionShader, "tempEvaporationFactor");
        uErosion.baseEvaporationRate   = glGetUniformLocation(erosionShader, "baseEvaporationRate");
        uErosion.flowMethod            = glGetUniformLocation(erosionShader, "flowMethod");
        uErosion.erosionStrength       = glGetUniformLocation(erosionShader, "erosionStrength");
        uErosion.waterFlowRate         = glGetUniformLocation(erosionShader, "waterFlowRate");
        uErosion.depositionSlope       = glGetUniformLocation(erosionShader, "depositionSlope");
        uErosion.waterErosionBoostThreshold = glGetUniformLocation(erosionShader, "waterErosionBoostThreshold");
        uErosion.waterErosionMaxBoost  = glGetUniformLocation(erosionShader, "waterErosionMaxBoost");
        uErosion.waterFlowHeightDivisor= glGetUniformLocation(erosionShader, "waterFlowHeightDivisor");
        uRain.width                    = glGetUniformLocation(rainShader,    "width");
        uRain.hashValue                = glGetUniformLocation(rainShader,    "hashValue");
        uRain.rainAmount               = glGetUniformLocation(rainShader,    "rainAmount");
        uRain.useClimate               = glGetUniformLocation(rainShader,    "useClimate");
        uRain.snowFallThreshold        = glGetUniformLocation(rainShader,    "snowFallThreshold");
        uRain.snowMeltThreshold        = glGetUniformLocation(rainShader,    "snowMeltThreshold");
        uRain.snowMeltRate             = glGetUniformLocation(rainShader,    "snowMeltRate");
        uRain.rainRandomBase           = glGetUniformLocation(rainShader,    "rainRandomBase");
        uRain.rainRandomRange          = glGetUniformLocation(rainShader,    "rainRandomRange");
        uRain.snowDensityRatio         = glGetUniformLocation(rainShader,    "snowDensityRatio");
        return true;
    }
    
    // syncFromLayerMap liest aus der CPU-LayerMap und befüllt tiles[] für den GPU-Upload.
    void syncFromLayerMap() {
        for(int y = 0; y < height; y++) {
            for(int x = 0; x < width; x++) {
                int idx = y * width + x;
                GPUTile& tile = tiles[idx];
                
                
                for(int layer = 0; layer < 8; layer++) {
                    SurfaceType type = static_cast<SurfaceType>(layer);
                    double heightInDM = layermap->get_height_of_type(x, y, type);
                    
                    
                    uint16_t heightDM = static_cast<uint16_t>(std::round(heightInDM));
                    tile.setHeight(layer, heightDM);
                }
            }
        }
    }
    
    // Liest den aktuellen Ping-Pong-Puffer von der GPU zurück in tiles[]. Blockiert bis fertig.
    void readGPUToTiles() {
        if (useBufferA) {
            
            gpuBufferA.read(tiles.data(), tiles.size());
        } else {
            
            gpuBufferB.read(tiles.data(), tiles.size());
        }
    }

    // Schreibt tiles[] in die CPU-LayerMap (für Rendering und Speichern).
    // Liest zuerst von der GPU (readGPUToTiles), dann schreibt alle Layer.
    void syncToLayerMap() {
        readGPUToTiles();
        syncLayerMapFromTiles();
    }
    
    
    void setClimateMaps(const std::vector<float>& moisture, 
                       const std::vector<float>& temperature) {
        std::cout << "Lade Klima-Daten zur GPU...\n";
        
        size_t expectedSize = static_cast<size_t>(width) * static_cast<size_t>(height);
        if (moisture.size() != expectedSize || temperature.size() != expectedSize) {
            std::cerr << "FEHLER: Klima-Map-Größe passt nicht zu Terrain-Größe!\n";
            std::cerr << "  Erwartet: " << expectedSize << ", Moisture: " << moisture.size() 
                     << ", Temperature: " << temperature.size() << "\n";
            return;
        }
        
        
        if (climateDataLoaded) {
            moistureBuffer.destroy();
            temperatureBuffer.destroy();
        }
        
        moistureBuffer.create(moisture.data(), moisture.size());
        temperatureBuffer.create(temperature.data(), temperature.size());
        
        climateDataLoaded = true;
        std::cout << "✓ Klima-Daten zur GPU geladen (" << moisture.size() << " Tiles)\n";
    }
    
    
    // Führt `iterations` Erosionsschritte aus. useBufferA bestimmt den aktuellen
    // Schreibpuffer; nach jedem Schritt wird getauscht (ping-pong).
    // Gibt false zurück wenn das GPU-System nicht initialisiert ist.
    [[nodiscard]] bool step(int iterations = 1,
              int flowMethod = 1,  // 0 = D4, 1 = D8
              bool useClimateModulation = true,
              float moistureErosionFactor = Config::Erosion::DEFAULT_MOISTURE_EROSION_FACTOR, 
              float tempEvaporationFactor = Config::Erosion::DEFAULT_TEMP_EVAPORATION_FACTOR,
              float baseEvaporationRate = Config::Erosion::DEFAULT_BASE_EVAPORATION,
              
              
              
              float erosionStrength = Config::Erosion::DEFAULT_EROSION_STRENGTH,
              float waterFlowRate = Config::Erosion::DEFAULT_WATER_FLOW_RATE,
              
              float snowMeltThreshold = Config::Erosion::DEFAULT_SNOW_TEMP_THRESHOLD,
              float snowMeltRate = Config::Erosion::DEFAULT_SNOW_MELT_RATE) {
        if (!gpuInitialized) {
            std::cerr << "WARNUNG: GPU Erosion nicht initialisiert!\n";
            return false;
        }
        
        
        int useClimate = (useClimateModulation && climateDataLoaded) ? 1 : 0;
        if (climateDataLoaded) {
            moistureBuffer.bind(2);
            temperatureBuffer.bind(3);
        }

        const uint32_t tileElementCount = static_cast<uint32_t>(width * height) * 4;
        const uint32_t copyGroups = (tileElementCount + 63) / 64;
        
        const uint32_t groupsX = (static_cast<uint32_t>(width)  + 15u) / 16u;
        const uint32_t groupsY = (static_cast<uint32_t>(height) + 15u) / 16u;

        for (int i = 0; i < iterations; i++) {
            GPUBuffer& inputBuf  = useBufferA ? gpuBufferA : gpuBufferB;
            GPUBuffer& outputBuf = useBufferA ? gpuBufferB : gpuBufferA;

            
            
            
            
            if (snowPresent) {
                glUseProgram(copyShader);
                glUniform1ui(uCopy.elementCount, tileElementCount);
                inputBuf.bind(0);
                gpuBufferMid.bind(1);
                ShaderManager::dispatchCompute(copyShader, copyGroups, 1, 1);
                glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

                inputBuf.bind(0);
                gpuBufferMid.bind(1);
                glUseProgram(snowShader);
                glUniform1ui(uSnow.width,              static_cast<uint32_t>(width));
                glUniform1i (uSnow.useClimate,          useClimate);
                glUniform1f (uSnow.snowMeltThreshold,   snowMeltThreshold);
                glUniform1f (uSnow.snowMeltRate,        snowMeltRate);
                glUniform1f (uSnow.snowCriticalSlope,   snowCriticalSlope);
                glUniform1ui(uSnow.maxSnowPerTile,      maxSnowPerTile);
                glUniform1f (uSnow.snowFlowMaxFraction, snowFlowMaxFraction);
                glUniform1f (uSnow.snowDensityRatio,    snowDensityRatio);
                ShaderManager::dispatchCompute(snowShader, groupsX, groupsY, 1);
                glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            } else {
                
                glUseProgram(copyShader);
                glUniform1ui(uCopy.elementCount, tileElementCount);
                inputBuf.bind(0);
                gpuBufferMid.bind(1);
                ShaderManager::dispatchCompute(copyShader, copyGroups, 1, 1);
                glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            }

            
            
            
            
            
            glUseProgram(copyShader);
            glUniform1ui(uCopy.elementCount, tileElementCount);
            gpuBufferMid.bind(0);
            outputBuf.bind(1);
            ShaderManager::dispatchCompute(copyShader, copyGroups, 1, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

            gpuBufferMid.bind(0);   
            outputBuf.bind(1);      
            
            glUseProgram(erosionShader);
            glUniform1ui(uErosion.width,                 static_cast<uint32_t>(width));
            glUniform1i (uErosion.useClimate,            useClimate);
            glUniform1f (uErosion.moistureErosionFactor, moistureErosionFactor);
            glUniform1f (uErosion.tempEvaporationFactor, tempEvaporationFactor);
            glUniform1f (uErosion.baseEvaporationRate,   baseEvaporationRate);
            glUniform1i (uErosion.flowMethod,            flowMethod);
            glUniform1f (uErosion.erosionStrength,            erosionStrength);
            glUniform1f (uErosion.waterFlowRate,              waterFlowRate);
            glUniform1f (uErosion.depositionSlope,            depositionSlope);
            glUniform1f (uErosion.waterErosionBoostThreshold, waterErosionBoostThreshold);
            glUniform1f (uErosion.waterErosionMaxBoost,       waterErosionMaxBoost);
            glUniform1ui(uErosion.waterFlowHeightDivisor,     Config::Erosion::WATER_FLOW_HEIGHT_DIVISOR);
            ShaderManager::dispatchCompute(erosionShader, groupsX, groupsY, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

            useBufferA = !useBufferA;  
        }
        
        
        readGPUToTiles();

        
        snowPresent = false;
        for (const auto& t : tiles) {
            if ((t.heights[0] & 0xFFFFu) > 0) { snowPresent = true; break; }
        }
        
        
        iterationsSinceLastUpdate += iterations;
        
        if (autoUpdateClimate && iterationsSinceLastUpdate >= climateUpdateInterval) {
            std::cout << "Automatisches Klima-Update nach " << iterationsSinceLastUpdate << " Iterationen...\n";
            updateClimate();
            iterationsSinceLastUpdate = 0;
        }
        return true;
    }
    
    // Führt einen Niederschlags-Pass auf dem aktuellen Puffer aus.
    // hashValue = 0 erzeugt automatisch einen Zufalls-Seed für räumliche Variation.
    [[nodiscard]] bool addRain(float rainAmount = Config::Erosion::DEFAULT_RAIN_AMOUNT, 
                 uint32_t hashValue = 0,
                 float snowFallThreshold = Config::Erosion::DEFAULT_SNOW_FALL_THRESHOLD,
                 float snowMeltRate = Config::Erosion::DEFAULT_SNOW_MELT_RATE,
                 float snowMeltThreshold = Config::Erosion::DEFAULT_SNOW_MELT_THRESHOLD) {
        if (!gpuInitialized) {
            std::cerr << "WARNUNG: GPU Erosion nicht initialisiert!\n";
            return false;
        }
        
        if (hashValue == 0) {
            hashValue = static_cast<uint32_t>(rand());
        }
        
        
        
        gpuBufferA.update(tiles.data(), tiles.size());
        gpuBufferA.bind(0);
        
        
        if (climateDataLoaded) {
            moistureBuffer.bind(1);
            temperatureBuffer.bind(2);
        }
        
        glUseProgram(rainShader);
        glUniform1ui(uRain.width,             width);
        glUniform1ui(uRain.hashValue,         hashValue);
        glUniform1f (uRain.rainAmount,        rainAmount);
        glUniform1i (uRain.useClimate,        climateDataLoaded ? 1 : 0);
        glUniform1f (uRain.snowFallThreshold, snowFallThreshold);
        glUniform1f (uRain.snowMeltThreshold, snowMeltThreshold);
        glUniform1f (uRain.snowMeltRate,      snowMeltRate);
        glUniform1f (uRain.rainRandomBase,    Config::Erosion::RAIN_RANDOM_BASE);
        glUniform1f (uRain.rainRandomRange,   Config::Erosion::RAIN_RANDOM_RANGE);
        glUniform1f (uRain.snowDensityRatio,  snowDensityRatio);
        
        const uint32_t gX = (static_cast<uint32_t>(width)  + 15u) / 16u;
        const uint32_t gY = (static_cast<uint32_t>(height) + 15u) / 16u;
        ShaderManager::dispatchCompute(rainShader, gX, gY, 1);
        
        
        
        gpuBufferA.read(tiles.data(), tiles.size());
        useBufferA = true;  
        return true;
    }
    
    
    void applyEnvironmentEffects(bool meltSnow, bool evaporateWater, float meltRate = Config::Erosion::DEFAULT_SNOW_MELT_RATE, float evaporationAmount = Config::Erosion::DEFAULT_EVAPORATION_AMOUNT) {
        if (!gpuInitialized) {
            std::cerr << "WARNUNG: GPU Erosion nicht initialisiert!\n";
            return;
        }
        
        if (!meltSnow && !evaporateWater) {
            return;  
        }
        
        
        gpuBufferA.update(tiles.data(), tiles.size());
        gpuBufferA.bind(0);
        
        
        int useTemp = climateDataLoaded ? 1 : 0;
        if (climateDataLoaded) {
            temperatureBuffer.bind(1);
        }
        
        glUseProgram(environmentShader);
        glUniform1ui(glGetUniformLocation(environmentShader, "width"), width);
        glUniform1i(glGetUniformLocation(environmentShader, "meltSnow"), meltSnow ? 1 : 0);
        glUniform1i(glGetUniformLocation(environmentShader, "evaporateWater"), evaporateWater ? 1 : 0);
        glUniform1i(glGetUniformLocation(environmentShader, "useTemperature"), useTemp);
        glUniform1f(glGetUniformLocation(environmentShader, "meltRate"), meltRate);
        glUniform1f(glGetUniformLocation(environmentShader, "meltBoost"), 1.0f);  
        glUniform1f(glGetUniformLocation(environmentShader, "evaporationAmount"), evaporationAmount);
        glUniform1i(glGetUniformLocation(environmentShader, "evaporationMode"), 0);  
        glUniform1f(glGetUniformLocation(environmentShader, "evaporationBoost"), 1.0f);
        glUniform1f(glGetUniformLocation(environmentShader, "snowDensityRatio"), snowDensityRatio);
        
        ShaderManager::dispatchCompute(environmentShader, height, 1, 1);
        
        
        gpuBufferA.read(tiles.data(), tiles.size());
        useBufferA = true;  
    }
    
    
    
    
    [[nodiscard]] bool meltSnow(
        float meltRate = Config::Erosion::DEFAULT_SNOW_MELT_RATE,  
        bool useTemperature = true,      
        float tempBoost = 1.0f           
    ) {
        if (!gpuInitialized) {
            std::cerr << "WARNUNG: GPU Erosion nicht initialisiert!\n";
            return false;
        }
        
        gpuBufferA.update(tiles.data(), tiles.size());
        gpuBufferA.bind(0);
        
        int useTemp = (useTemperature && climateDataLoaded) ? 1 : 0;
        if (climateDataLoaded) {
            temperatureBuffer.bind(1);
        }
        
        glUseProgram(environmentShader);
        glUniform1ui(glGetUniformLocation(environmentShader, "width"), width);
        glUniform1i(glGetUniformLocation(environmentShader, "useTemperature"), useTemp);
        
        
        glUniform1i(glGetUniformLocation(environmentShader, "meltSnow"), 1);
        glUniform1f(glGetUniformLocation(environmentShader, "meltRate"), meltRate);
        glUniform1f(glGetUniformLocation(environmentShader, "meltBoost"), tempBoost);
        glUniform1f(glGetUniformLocation(environmentShader, "snowDensityRatio"), snowDensityRatio);
        
        
        glUniform1i(glGetUniformLocation(environmentShader, "evaporateWater"), 0);
        
        ShaderManager::dispatchCompute(environmentShader, height, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        
        
        gpuBufferA.read(tiles.data(), tiles.size());
        useBufferA = true;  
        return true;
    }
    
    
    [[nodiscard]] bool evaporateWater(
        float evaporateAmount = Config::Erosion::DEFAULT_EVAPORATION_AMOUNT,  
        bool useRelative = false,        
        bool useTemperature = true,      
        float tempBoost = 1.0f           
    ) {
        if (!gpuInitialized) {
            std::cerr << "WARNUNG: GPU Erosion nicht initialisiert!\n";
            return false;
        }
        
        gpuBufferA.update(tiles.data(), tiles.size());
        gpuBufferA.bind(0);
        
        int useTemp = (useTemperature && climateDataLoaded) ? 1 : 0;
        if (climateDataLoaded) {
            temperatureBuffer.bind(1);
        }
        
        glUseProgram(environmentShader);
        glUniform1ui(glGetUniformLocation(environmentShader, "width"), width);
        glUniform1i(glGetUniformLocation(environmentShader, "useTemperature"), useTemp);
        
        
        glUniform1i(glGetUniformLocation(environmentShader, "meltSnow"), 0);
        
        
        glUniform1i(glGetUniformLocation(environmentShader, "evaporateWater"), 1);
        glUniform1f(glGetUniformLocation(environmentShader, "evaporationAmount"), evaporateAmount);
        glUniform1i(glGetUniformLocation(environmentShader, "evaporationMode"), useRelative ? 1 : 0);
        glUniform1f(glGetUniformLocation(environmentShader, "evaporationBoost"), tempBoost);
        
        ShaderManager::dispatchCompute(environmentShader, height, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        
        
        gpuBufferA.read(tiles.data(), tiles.size());
        useBufferA = true;  
        return true;
    }
    
    
    
    void setGenerator(GeologikGenerator* gen) { 
        generator = gen; 
    }
    
    void setAutoUpdateClimate(bool enable) { 
        autoUpdateClimate = enable; 
    }
    
    void setClimateUpdateInterval(int interval) { 
        climateUpdateInterval = interval; 
    }
    
    int getIterationsSinceLastUpdate() const { 
        return iterationsSinceLastUpdate; 
    }
    
    
    void updateClimate() {
        if (!generator) {
            std::cerr << "Warnung: Kein Generator gesetzt, Klima-Update übersprungen\n";
            return;
        }
        
        auto startTime = std::chrono::high_resolution_clock::now();
        
        
        
        
        syncToLayerMap();
        
        
        generator->updateTopographicMaps();  
        
        
        const auto& newMoisture = generator->getEffectiveMoistureMap();
        const auto& newTemp = generator->getEffectiveTemperatureMap();
        
        if (climateDataLoaded) {
            moistureBuffer.update(newMoisture.data(), newMoisture.size());
            temperatureBuffer.update(newTemp.data(), newTemp.size());
        }
        
        auto endTime = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
        
        std::cout << "Klima aktualisiert in " << duration.count() << "ms\n";
    }
    
public:
    
    
    
    void syncLayerMapFromTiles() {
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                int idx = y * width + x;
                
                
                layermap->clear(x, y);
                
                
                for (int layer = 7; layer >= 0; layer--) {
                    uint16_t heightDM = tiles[idx].getHeight(layer);
                    
                    if (heightDM > 0) {
                        double heightInDM = static_cast<double>(heightDM);
                        SurfaceType type = static_cast<SurfaceType>(layer);
                        
                        Section* sec = layermap->pool.get(heightInDM, type);
                        if (sec != nullptr) {
                            layermap->add(x, y, sec);
                        }
                    }
                }
            }
        }
    }
    
public:
    
    
    void destroy() {
        if (erosionShader) {
            ShaderManager::deleteProgram(erosionShader);
            erosionShader = 0;
        }
        if (snowShader) {
            ShaderManager::deleteProgram(snowShader);
            snowShader = 0;
        }
        if (environmentShader) {
            ShaderManager::deleteProgram(environmentShader);
            environmentShader = 0;
        }
        if (rainShader) {
            ShaderManager::deleteProgram(rainShader);
            rainShader = 0;
        }
        if (copyShader) {
            ShaderManager::deleteProgram(copyShader);
            copyShader = 0;
        }
        gpuBufferA.destroy();
        gpuBufferB.destroy();
        gpuBufferMid.destroy();
        moistureBuffer.destroy();
        temperatureBuffer.destroy();
        gpuInitialized = false;
        climateDataLoaded = false;
    }
};

