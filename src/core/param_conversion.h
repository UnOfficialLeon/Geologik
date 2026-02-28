#pragma once

#include "config.h"
#include "application_state.h"
#include "../terrain/geologik_config.h"

// Überträgt die UI-seitigen TerrainGenParams in die globalen GeologikConfig-Strukturen.
// Muss vor jedem Aufruf von GeologikGenerator::generate() aufgerufen werden.
inline void applyTerrainParamsToConfig(const AppState::TerrainGenParams& params) {
    
    GeologikConfig::globalSeed = params.seed;

    
    for (int i = 0; i < 8; i++) {
        GeologikConfig::LAYER_RANGES[i].minHeight                    = params.layerMinHeight[i];
        GeologikConfig::LAYER_RANGES[i].maxHeight                    = params.layerMaxHeight[i];
        GeologikConfig::LAYER_RANGES[i].enabled                      = params.layerGenerationEnabled[i];
        GeologikConfig::LAYER_RANGES[i].noiseParams.initialInfluence = params.layerInitialInfluence[i];
        GeologikConfig::LAYER_RANGES[i].noiseParams.scaleGradient    = params.layerScaleGradient[i];
        GeologikConfig::LAYER_RANGES[i].regionParams.useRegionMap    = params.layerUseRegionMap[i];
        GeologikConfig::LAYER_RANGES[i].regionParams.regionThreshold = params.layerRegionThreshold[i];
    }

    
    GeologikConfig::moistureNoiseParams.initialInfluence        = params.moistureInitialInfluence;
    GeologikConfig::moistureNoiseParams.scaleGradient           = params.moistureScaleGradient;
    GeologikConfig::temperatureNoiseParams.initialInfluence     = params.temperatureInitialInfluence;
    GeologikConfig::temperatureNoiseParams.scaleGradient        = params.temperatureScaleGradient;
    GeologikConfig::windDirectionNoiseParams.initialInfluence   = params.windDirectionInitialInfluence;
    GeologikConfig::windDirectionNoiseParams.scaleGradient      = params.windDirectionScaleGradient;

    
    GeologikConfig::climateParams.lapseRate          = params.lapseRate;
    GeologikConfig::climateParams.exposureStrength   = params.exposureStrength;
    GeologikConfig::climateParams.windDirection      = params.windDirection;
    GeologikConfig::climateParams.orographicStrength = params.orographicStrength;

    
    GeologikConfig::terrainScale.pixelSize = params.pixelSize;

    
    GeologikConfig::biomeRules.grassMinTemperature = params.grassMinTemperature;
    GeologikConfig::biomeRules.grassMinMoisture    = params.grassMinMoisture;
    GeologikConfig::biomeRules.snowMaxTemperature  = params.snowMaxTemperature;
    GeologikConfig::biomeRules.soilMoistureFactor  = params.soilMoistureFactor;
    GeologikConfig::biomeRules.sandMinTemperature  = params.sandMinTemperature;
    GeologikConfig::biomeRules.sandMaxMoisture     = params.sandMaxMoisture;
}

// Wandelt einen normalisierten Temperaturwert [0..1] in Grad Celsius um.
// Verwendet Config::TEMP_MIN_C und Config::TEMP_MAX_C als Grenzen.
inline float normToCelsius(float norm) {
    return Config::TEMP_MIN_C + norm * (Config::TEMP_MAX_C - Config::TEMP_MIN_C);
}
