// Datenhaltungsstrukturen des Anwendungszustands.
// Werden als reine Daten an UI und Application weitergereicht.
// Enums und Structs haben keine Logik – ausschließlich Konfigurationsfelder.
#pragma once

#include "config.h"
#include "../terrain/geologik_config.h"
#include <string>

namespace AppState {
    
    
    

    // Welches Datenlayer auf dem Terrain visualisiert wird.
    enum VisualizationMode {
        VIZ_LAYERS = 0,      
        VIZ_MOISTURE,        
        VIZ_TEMPERATURE,     
        VIZ_MOISTURE_EFF,
        VIZ_TEMPERATURE_EFF,
        VIZ_SLOPE,
        VIZ_ASPECT,
        VIZ_WIND_DIRECTION
    };
    
    
    
    

    // Wasser-Flow-Algorithmus: D4 = 4 orthogonale Nachbarn, D8 = alle 8 Nachbarn.
    // D8 ist realistischer, aber leicht teurer wegen der Diagonalen.
    enum FlowMethod {
        FLOW_D4 = 0,              
        FLOW_D8 = 1               
        
    };
    
    

    // Alle zur Laufzeit vom Nutzer einstellbaren Erosions-Parameter.
    // Wird direkt an ErosionSystem::step() und addRain() weitergegeben.
    struct ErosionState {
        
        bool running = false;
        bool addRainManually = false;
        bool meltSnowManually = false;
        bool evaporateManually = false;
        
        
        FlowMethod flowMethod = FLOW_D8;          
        bool useClimateModulation = true;         
        
        
        int speed = Config::Visualization::DEFAULT_EROSION_SPEED;  
        int iterations = 0;
        
        
        float rainAmount = Config::Erosion::DEFAULT_RAIN_AMOUNT;
        float evaporationAmount = Config::Erosion::DEFAULT_EVAPORATION_AMOUNT;
        float meltRate = Config::Erosion::DEFAULT_MELT_RATE;
        
        
        bool useTemperatureMelt = true;         
        float meltBoost = 1.0f;                 
        bool useRelativeEvaporation = false;    
        bool useTemperatureEvap = true;         
        float evapBoost = 1.0f;                 
        
        
        bool autoUpdateClimate = Config::Erosion::DEFAULT_AUTO_UPDATE_CLIMATE;
        int climateUpdateInterval = Config::Erosion::DEFAULT_CLIMATE_UPDATE_INTERVAL;
        
        
        float moistureErosionFactor = Config::Erosion::DEFAULT_MOISTURE_EROSION_FACTOR;
        float tempEvaporationFactor = Config::Erosion::DEFAULT_TEMP_EVAPORATION_FACTOR;
        float baseEvaporationRate = Config::Erosion::DEFAULT_BASE_EVAPORATION;  
        
        
        float snowFallThreshold   = Config::Erosion::DEFAULT_SNOW_FALL_THRESHOLD; 
        float snowMeltThreshold   = Config::Erosion::DEFAULT_SNOW_MELT_THRESHOLD; 
        float snowTempThreshold   = Config::Erosion::DEFAULT_SNOW_FALL_THRESHOLD; 
        float snowMeltRate        = Config::Erosion::DEFAULT_SNOW_MELT_RATE;
        float snowCriticalSlope   = Config::Erosion::DEFAULT_SNOW_CRITICAL_SLOPE;
        float snowFlowMaxFraction = Config::Erosion::DEFAULT_SNOW_FLOW_MAX_FRACTION;
        uint32_t maxSnowPerTile   = Config::Erosion::DEFAULT_MAX_SNOW_PER_TILE;
        float snowDensityRatio    = Config::Erosion::SNOW_DENSITY_RATIO;
        
        
        float erosionStrength = Config::Erosion::DEFAULT_EROSION_STRENGTH;
        float waterFlowRate = Config::Erosion::DEFAULT_WATER_FLOW_RATE;

        
        float depositionSlope             = Config::Erosion::DEPOSITION_SLOPE;
        float waterErosionBoostThreshold  = Config::Erosion::WATER_EROSION_BOOST_THRESHOLD;
        float waterErosionMaxBoost        = Config::Erosion::WATER_EROSION_MAX_BOOST;
        
        
        
        
        
        
        int rainInterval = Config::Erosion::DEFAULT_RAIN_INTERVAL;  
        int topoInterval = Config::Erosion::DEFAULT_TOPO_INTERVAL;  
        int meshInterval = Config::Erosion::DEFAULT_MESH_INTERVAL;  
        bool coupleMeshToSpeed = true;  
    };
    
    
    

    // Steuert Rendering-Optionen und visuelle Darstellung des Terrains.
    struct VisualizationState {
        
        float currentSlice = Config::Visualization::DEFAULT_SLICE;
        bool sliceEnabled = Config::Visualization::SLICE_ENABLED_DEFAULT;
        
        
        bool wireframe = false;
        
        
        float currentScale = 0.01f;  
        bool useAutoScale = true;
        
        
        bool layerVisible[8] = {true, true, true, true, true, true, true, true};
        
        
        VisualizationMode vizMode = VIZ_LAYERS;
        
        
        bool autoNormalizeMoisture = Config::Visualization::AUTO_NORMALIZE_MOISTURE;
        bool autoNormalizeTemperature = Config::Visualization::AUTO_NORMALIZE_TEMPERATURE;
        bool autoNormalizeMoistureEff = Config::Visualization::AUTO_NORMALIZE_MOISTURE_EFF;
        bool autoNormalizeTemperatureEff = Config::Visualization::AUTO_NORMALIZE_TEMPERATURE_EFF;
        bool autoNormalizeSlope = Config::Visualization::AUTO_NORMALIZE_SLOPE;
        
        
        bool allLayersVisible() const {
            for (int i = 0; i < 8; i++) {
                if (!layerVisible[i]) return false;
            }
            return true;
        }
        
        
        void setAllLayersVisible(bool visible) {
            for (int i = 0; i < 8; i++) {
                layerVisible[i] = visible;
            }
        }
    };
    
    
    

    // Orbit-Kamera: sphärische Koordinaten plus lateralen Offset.
    struct CameraState {
        
        float distance = Config::Camera::INITIAL_DISTANCE;
        float angleX = Config::Camera::INITIAL_PITCH;
        float angleY = Config::Camera::INITIAL_YAW;
        
        
        float offsetX = 0.0f;
        float offsetZ = 0.0f;
        
        
        bool mousePressed = false;
        
        
        void reset() {
            distance = Config::Camera::INITIAL_DISTANCE;
            angleX = Config::Camera::INITIAL_PITCH;
            angleY = Config::Camera::INITIAL_YAW;
            offsetX = 0.0f;
            offsetZ = 0.0f;
        }
        
        
        void resetOffset() {
            offsetX = 0.0f;
            offsetZ = 0.0f;
        }
    };
    
    
    

    // Parameter zur Terrain-Generierung. Mäßigt GeologikConfig
    // vor jedem Neugenerierungsaufruf über applyTerrainParamsToConfig().
    struct TerrainGenParams {
        
        int width = Config::Terrain::DEFAULT_WIDTH;
        int height = Config::Terrain::DEFAULT_HEIGHT;
        
        
        int seed = Config::Geologik::DEFAULT_SEED;
        
        
        bool coupleDimensions = true;     
        bool enforcePowerOf2 = false;     
        
        
        int layerMinHeight[8];
        int layerMaxHeight[8];
        bool layerGenerationEnabled[8];
        
        
        float layerInitialInfluence[8];
        float layerScaleGradient[8];
        
        
        bool layerUseRegionMap[8];
        float layerRegionThreshold[8];
        
        
        float moistureInitialInfluence = GeologikConfig::moistureNoiseParams.initialInfluence;
        float moistureScaleGradient = GeologikConfig::moistureNoiseParams.scaleGradient;
        float temperatureInitialInfluence = GeologikConfig::temperatureNoiseParams.initialInfluence;
        float temperatureScaleGradient = GeologikConfig::temperatureNoiseParams.scaleGradient;
        float windDirectionInitialInfluence = GeologikConfig::windDirectionNoiseParams.initialInfluence;
        float windDirectionScaleGradient = GeologikConfig::windDirectionNoiseParams.scaleGradient;
        
        
        float lapseRate = GeologikConfig::climateParams.lapseRate;
        float exposureStrength = GeologikConfig::climateParams.exposureStrength;
        float windDirection = GeologikConfig::climateParams.windDirection;  
        float orographicStrength = GeologikConfig::climateParams.orographicStrength;
        
        
        float pixelSize = GeologikConfig::terrainScale.pixelSize;
        
        
        float grassMinTemperature = GeologikConfig::biomeRules.grassMinTemperature;
        float grassMinMoisture = GeologikConfig::biomeRules.grassMinMoisture;
        float snowMaxTemperature = GeologikConfig::biomeRules.snowMaxTemperature;
        float soilMoistureFactor = GeologikConfig::biomeRules.soilMoistureFactor;
        float sandMinTemperature = GeologikConfig::biomeRules.sandMinTemperature;
        float sandMaxMoisture = GeologikConfig::biomeRules.sandMaxMoisture;
        
        
        TerrainGenParams() {
            
            for (int i = 0; i < 8; i++) {
                layerMinHeight[i] = GeologikConfig::LAYER_RANGES[i].minHeight;
                layerMaxHeight[i] = GeologikConfig::LAYER_RANGES[i].maxHeight;
                layerGenerationEnabled[i] = GeologikConfig::LAYER_RANGES[i].enabled;
                layerInitialInfluence[i] = GeologikConfig::LAYER_RANGES[i].noiseParams.initialInfluence;
                layerScaleGradient[i] = GeologikConfig::LAYER_RANGES[i].noiseParams.scaleGradient;
                layerUseRegionMap[i] = GeologikConfig::LAYER_RANGES[i].regionParams.useRegionMap;
                layerRegionThreshold[i] = GeologikConfig::LAYER_RANGES[i].regionParams.regionThreshold;
            }
        }
        
        
        void resetToDefaults() {
            width = Config::Terrain::DEFAULT_WIDTH;
            height = Config::Terrain::DEFAULT_HEIGHT;
            seed = Config::Geologik::DEFAULT_SEED;
            
            
            moistureInitialInfluence = GeologikConfig::moistureNoiseParams.initialInfluence;
            moistureScaleGradient = GeologikConfig::moistureNoiseParams.scaleGradient;
            temperatureInitialInfluence = GeologikConfig::temperatureNoiseParams.initialInfluence;
            temperatureScaleGradient = GeologikConfig::temperatureNoiseParams.scaleGradient;
            windDirectionInitialInfluence = GeologikConfig::windDirectionNoiseParams.initialInfluence;
            windDirectionScaleGradient = GeologikConfig::windDirectionNoiseParams.scaleGradient;
            windDirectionInitialInfluence = GeologikConfig::windDirectionNoiseParams.initialInfluence;
            windDirectionScaleGradient = GeologikConfig::windDirectionNoiseParams.scaleGradient;
            
            
            lapseRate = GeologikConfig::climateParams.lapseRate;
            exposureStrength = GeologikConfig::climateParams.exposureStrength;
            windDirection = GeologikConfig::climateParams.windDirection;  
            orographicStrength = GeologikConfig::climateParams.orographicStrength;
            
            
            pixelSize = GeologikConfig::terrainScale.pixelSize;
            
            
            grassMinTemperature = GeologikConfig::biomeRules.grassMinTemperature;
            grassMinMoisture = GeologikConfig::biomeRules.grassMinMoisture;
            snowMaxTemperature = GeologikConfig::biomeRules.snowMaxTemperature;
            soilMoistureFactor = GeologikConfig::biomeRules.soilMoistureFactor;
            sandMinTemperature = GeologikConfig::biomeRules.sandMinTemperature;
            sandMaxMoisture = GeologikConfig::biomeRules.sandMaxMoisture;
            
            
            for (int i = 0; i < 8; i++) {
                layerMinHeight[i] = GeologikConfig::LAYER_RANGES[i].minHeight;
                layerMaxHeight[i] = GeologikConfig::LAYER_RANGES[i].maxHeight;
                layerGenerationEnabled[i] = GeologikConfig::LAYER_RANGES[i].enabled;
                layerInitialInfluence[i] = GeologikConfig::LAYER_RANGES[i].noiseParams.initialInfluence;
                layerScaleGradient[i] = GeologikConfig::LAYER_RANGES[i].noiseParams.scaleGradient;
                layerUseRegionMap[i] = GeologikConfig::LAYER_RANGES[i].regionParams.useRegionMap;
                layerRegionThreshold[i] = GeologikConfig::LAYER_RANGES[i].regionParams.regionThreshold;
            }
        }
    };
    
    
    

    struct SaveDialogState {
        bool showDialog = false;
        char filename[256] = "terrain_layermap.dat";
        bool fileAlreadyExists = false;
    };
    
    
    

    struct LoadDialogState {
        char filename[256] = "terrain_layermap.dat";
    };
    
} 

