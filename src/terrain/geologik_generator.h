// Prozeduraler Terrain-Generator.
//
// Erzeugt ein vollständiges LayerMap durch:
//   1. Multi-Scale-Noise für jeden Layer und Klimakarte (Feuchte, Temperatur, Wind)
//   2. Schichten-Generierung in festgelegter Reihenfolge (Grundgestein zuerst)
//   3. Biom-Zuweisung basierend auf Temperatur, Feuchte und Gefälle
//   4. Berechnung von Gefälle-/Aspekt-Karten und dem effektiven Klima
//      (Temperatur unter Höhenkorrektur, Feuchte mit orographischem Effekt)
//
// updateTopographicMaps() inkrementell neu berechnen, wenn sich das Terrain
// durch Erosion verändert hat.
#pragma once

#include "layer_map.h"
#include "geologik_config.h"
#include "../core/multiscale_noise.h"
#include <vector>
#include <iostream>
#include <algorithm>

class GeologikGenerator {
private:
    MultiScaleNoise noise;
    LayerMap layerMap;
    int width, height;
    
    
    std::vector<std::vector<float>> layerNoiseMaps;
    
    
    std::vector<std::vector<float>> regionNoiseMaps;
    
    // Roh-Klimakarten (Noise-basiert, nicht höhenkorrigiert).
    std::vector<float> moistureMap;
    std::vector<float> temperatureMap;
    std::vector<float> windDirectionMap;
    
    // Topographische Ableitungen (werden nach Erosionsänderungen via updateTopographicMaps() aktualisiert).
    std::vector<float> slopeMap;   // Gefälle in Grad
    std::vector<float> aspectMap;  // Hangausrichtung in Grad (0=N, 90=O)
    
    // Höhenkorrigiertes Klima: Feuchte mit orographischem Effekt, Temperatur mit Lapse-Rate.
    // Werden im Erosionssystem (rain.comp, erosion.comp) direkt verwendet.
    std::vector<float> effectiveMoistureMap;
    std::vector<float> effectiveTemperatureMap;
    
    // Vorab berechnete Hilfsdaten während der Generierung, um mehrfaches
    // Iterieren über die Kacheln für die Biom-Zuweisung zu vermeiden.
    std::vector<double> totalHeights;  // Gesamthöhe pro Kachel
    std::vector<bool>   hasLimestone;  // Ob eine Kalksteinschicht vorhanden ist
    std::vector<double> soilDepth;     // Gesamte Bodendicke (für Gras-Zuweisung)
    
public:
    // Setzt Seed, konfiguriert GeologikConfig und initialisiert Region-Maps.
    GeologikGenerator(uint32_t seed = 12345) : noise(seed) {
        noise.setSeed(seed);
        GeologikConfig::globalSeed = seed;
        GeologikConfig::setupRegionMaps(); 
    }
    
    void setSeed(uint32_t seed) {
        noise.setSeed(seed);
        GeologikConfig::globalSeed = seed;
    }
    
    
    void setLayerNoiseParams(int layerType, float initialInfluence, float scaleGradient) {
        if (layerType >= 0 && layerType < 8) {
            GeologikConfig::LAYER_RANGES[layerType].noiseParams.initialInfluence = initialInfluence;
            GeologikConfig::LAYER_RANGES[layerType].noiseParams.scaleGradient = scaleGradient;
        }
    }
    
    // Vollständige Neugeneration des Terrains. Schritte:
    //   Noise-Maps → Layer-Generierung → Gefälle/Aspekt → Effektives Klima.
    void generate(int mapWidth, int mapHeight) {
        width = mapWidth;
        height = mapHeight;
        
        std::cout << "\n=== Geologik-Style Terrain-Generierung ===\n";
        std::cout << "Größe: " << width << "×" << height << "\n";
        std::cout << "Seed: " << GeologikConfig::globalSeed << "\n";
        std::cout << "Biom-Regeln: " << (GeologikConfig::USE_BIOME_RULES ? "AN" : "AUS") << "\n";
        std::cout << "Region-Maps: ";
        int regionMapCount = 0;
        for (int i = 0; i < 8; i++) {
            if (GeologikConfig::LAYER_RANGES[i].regionParams.useRegionMap) {
                regionMapCount++;
            }
        }
        std::cout << regionMapCount << " Layer\n";
        
        
        layerMap.pool.reserve(width * height * 8);
        layerMap.initialize(LayerMap::Dimensions(width, height));
        
        
        totalHeights.assign(width * height, 0.0);
        hasLimestone.assign(width * height, false);
        soilDepth.assign(width * height, 0.0);
        
        
        std::cout << "\n--- Noise-Generierung ---\n";
        generateNoiseMaps();
        
        
        std::cout << "\n--- Layer-Generierung ---\n";
        generateLayers();
        
        
        calculateSlopeAspect();
        
        
        calculateEffectiveClimate();
        
        
        printMapStatistics();
        
        std::cout << "\n✓ Geologik-Terrain generiert!\n";
        std::cout << "  Pool-Nutzung: " << layerMap.pool.count() << " Sections\n";
        
        
        printStatistics();
    }
    
    LayerMap& getLayerMap() { return layerMap; }
    const LayerMap& getLayerMap() const { return layerMap; }
    
    
    const std::vector<float>& getMoistureMap() const { return moistureMap; }
    const std::vector<float>& getTemperatureMap() const { return temperatureMap; }
    const std::vector<float>& getWindDirectionMap() const { return windDirectionMap; }
    
    
    const std::vector<float>& getSlopeMap() const { return slopeMap; }
    const std::vector<float>& getAspectMap() const { return aspectMap; }
    
    
    const std::vector<float>& getEffectiveMoistureMap() const { return effectiveMoistureMap; }
    const std::vector<float>& getEffectiveTemperatureMap() const { return effectiveTemperatureMap; }
    
    // Aktualisiert Gefälle-, Aspekt- und effektive Klimakarten nach Erosionsänderungen.
    // Wesentlich schneller als eine vollständige Neugeneration.
    void updateTopographicMaps() {
        
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                int idx = y * width + x;
                totalHeights[idx] = layerMap.height(x, y);
            }
        }
        
        
        calculateSlopeAspect();
        
        
        calculateEffectiveClimate();
    }
    
private:

    

    float calculateEdgeDistance(const std::vector<float>& regionMap, float threshold, 
                                int x, int y, int edgeRadius = 4) const {
        float minDistance = static_cast<float>(edgeRadius + 1); 
        
        
        for (int dy = -edgeRadius; dy <= edgeRadius; dy++) {
            for (int dx = -edgeRadius; dx <= edgeRadius; dx++) {
                int nx = x + dx;
                int ny = y + dy;
                
                
                if (nx < 0 || nx >= width || ny < 0 || ny >= height) {
                    minDistance = 0.0f; 
                    continue;
                }
                
                int nIdx = ny * width + nx;
                float neighborRegionNoise = regionMap[nIdx];
                
                
                if (neighborRegionNoise < threshold) {
                    float dist = std::sqrt(static_cast<float>(dx*dx + dy*dy));
                    if (dist < minDistance) {
                        minDistance = dist;
                    }
                }
            }
        }
        
        
        if (minDistance <= 0.0f) return 0.0f;  
        if (minDistance >= edgeRadius) return 1.0f;  
        
        
        float normalizedDist = minDistance / static_cast<float>(edgeRadius);
        return normalizedDist * normalizedDist;  
    }
    
    

    void generateNoiseMaps() {
        layerNoiseMaps.clear();
        layerNoiseMaps.resize(8);
        regionNoiseMaps.clear();
        regionNoiseMaps.resize(8);
        
        for (int layerType = 0; layerType < 8; layerType++) {
            const auto& range = GeologikConfig::LAYER_RANGES[layerType];
            
            if (!range.enabled) {
                
                layerNoiseMaps[layerType].assign(width * height, 0.0f);
                regionNoiseMaps[layerType].assign(width * height, 1.0f); 
                continue;
            }
            
            
            const auto& noiseParams = range.noiseParams;
            noise.setSeed(GeologikConfig::globalSeed + noiseParams.seedOffset);
            
            std::cout << "Layer " << layerType << " (" 
                      << Surface::typeNames[layerType] << "): "
                      << "influence=" << noiseParams.initialInfluence 
                      << ", gradient=" << noiseParams.scaleGradient;
            
            layerNoiseMaps[layerType] = noise.generate(
                width, height,
                noiseParams.initialInfluence,
                noiseParams.scaleGradient
            );
            
            
            const auto& regionParams = range.regionParams;
            if (regionParams.useRegionMap) {
                const auto& regionNoiseParams = regionParams.noiseParams;
                noise.setSeed(GeologikConfig::globalSeed + regionNoiseParams.seedOffset);
                
                std::cout << " + RegionMap (threshold=" << regionParams.regionThreshold << ")";
                
                regionNoiseMaps[layerType] = noise.generate(
                    width, height,
                    regionNoiseParams.initialInfluence,
                    regionNoiseParams.scaleGradient
                );
            } else {
                
                regionNoiseMaps[layerType].assign(width * height, 1.0f);
            }
            
            std::cout << "\n";
        }
        
        
        std::cout << "\n--- Klima-Maps Generierung ---\n";
        
        
        noise.setSeed(GeologikConfig::globalSeed + 
                      GeologikConfig::moistureNoiseParams.seedOffset);
        std::cout << "Moisture Map: influence=" 
                  << GeologikConfig::moistureNoiseParams.initialInfluence 
                  << ", gradient=" 
                  << GeologikConfig::moistureNoiseParams.scaleGradient << "\n";
        moistureMap = noise.generate(width, height,
            GeologikConfig::moistureNoiseParams.initialInfluence,
            GeologikConfig::moistureNoiseParams.scaleGradient);
        
        
        noise.setSeed(GeologikConfig::globalSeed + 
                      GeologikConfig::temperatureNoiseParams.seedOffset);
        std::cout << "Temperature Map: influence=" 
                  << GeologikConfig::temperatureNoiseParams.initialInfluence 
                  << ", gradient=" 
                  << GeologikConfig::temperatureNoiseParams.scaleGradient << "\n";
        temperatureMap = noise.generate(width, height,
            GeologikConfig::temperatureNoiseParams.initialInfluence,
            GeologikConfig::temperatureNoiseParams.scaleGradient);
        
        
        noise.setSeed(GeologikConfig::globalSeed + 
                      GeologikConfig::windDirectionNoiseParams.seedOffset);
        std::cout << "Wind Direction Map: influence=" 
                  << GeologikConfig::windDirectionNoiseParams.initialInfluence 
                  << ", gradient=" 
                  << GeologikConfig::windDirectionNoiseParams.scaleGradient << "\n";
        windDirectionMap = noise.generate(width, height,
            GeologikConfig::windDirectionNoiseParams.initialInfluence,
            GeologikConfig::windDirectionNoiseParams.scaleGradient);
    }
    
    

    void generateLayers() {
        
        for (int i = 0; i < 8; i++) {
            int layerType = GeologikConfig::GENERATION_ORDER[i];
            
            if (!GeologikConfig::LAYER_RANGES[layerType].enabled) {
                std::cout << "⊘ " << Surface::typeNames[layerType] << " (deaktiviert)\n";
                continue;
            }
            
            std::cout << "▸ " << Surface::typeNames[layerType] << "...\n";
            generateLayerType(layerType);
            
            
            if (layerType == 4) { 
                std::cout << "  ↳ Berechne Zwischentopografie für Biome-Regeln...\n";
                calculateSlopeAspect();
            }
        }
    }
    
    

    void generateLayerType(int layerType) {
        const auto& range = GeologikConfig::LAYER_RANGES[layerType];
        const auto& regionParams = range.regionParams;
        SurfaceType surfType = static_cast<SurfaceType>(layerType);
        
        int generatedCount = 0;
        int skippedByRules = 0;
        int skippedByHeight = 0;
        int skippedByRegion = 0;
        
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                int idx = y * width + x;
                
                
                float noiseValue = layerNoiseMaps[layerType][idx];

                if (layerType == 6) { 
                    noiseValue = noiseValue * noiseValue * noiseValue; 
                }
                
                
                float regionFactor = 1.0f;
                if (regionParams.useRegionMap) {
                    float regionNoise = regionNoiseMaps[layerType][idx];
                    
                    
                    if (regionNoise < regionParams.regionThreshold) {
                        regionFactor = 0.0f; 
                    } else {
                        
                        regionFactor = (regionNoise - regionParams.regionThreshold) / 
                                      (1.0f - regionParams.regionThreshold);
                        
                        
                        
                        float edgeFactor = calculateEdgeDistance(
                            regionNoiseMaps[layerType], 
                            regionParams.regionThreshold, 
                            x, y, 
                            4  
                        );
                        
                        regionFactor *= edgeFactor;  
                    }
                    
                    if (regionFactor == 0.0f) {
                        skippedByRegion++;
                        continue;
                    }
                }
                
                
                double thickness = range.minHeight + 
                                  noiseValue * (range.maxHeight - range.minHeight);
                
                
                thickness *= regionFactor;
                
                
                if (thickness <= 0.0) {
                    skippedByHeight++;
                    continue;
                }
                
                
                if (GeologikConfig::USE_BIOME_RULES) {
                    if (!checkBiomeRules(layerType, x, y, thickness)) {
                        skippedByRules++;
                        continue;
                    }
                }
                
                
                Section* section = layerMap.pool.get(thickness, surfType);
                if (section != nullptr) {
                    layerMap.add(x, y, section);
                    generatedCount++;
                    
                    
                    totalHeights[idx] += thickness;
                    
                    if (layerType == 5) { 
                        hasLimestone[idx] = true;
                    }
                    if (layerType == 3) { 
                        soilDepth[idx] += thickness;
                    }
                }
            }
        }
        
        std::cout << "  ✓ " << generatedCount << " Sections generiert";
        if (skippedByRules > 0 || skippedByHeight > 0 || skippedByRegion > 0) {
            std::cout << " (übersprungen: ";
            if (skippedByRegion > 0) std::cout << skippedByRegion << " Region, ";
            if (skippedByRules > 0) std::cout << skippedByRules << " Regeln, ";
            if (skippedByHeight > 0) std::cout << skippedByHeight << " Höhe";
            std::cout << ")";
        }
        std::cout << "\n";
    }
    
    

    bool checkBiomeRules(int layerType, int x, int y, double& thickness) {
        int idx = y * width + x;
        const auto& rules = GeologikConfig::biomeRules;
        
        
        
        bool useEffectiveClimate = (!effectiveTemperatureMap.empty() && 
                                    !effectiveMoistureMap.empty() &&
                                    idx < static_cast<int>(effectiveTemperatureMap.size()));
        
        bool useBaseClimate = (!moistureMap.empty() && 
                              !temperatureMap.empty() &&
                              idx < static_cast<int>(moistureMap.size()));
        
        float effTemp = 0.5f;      
        float effMoisture = 0.5f;  
        
        if (useEffectiveClimate) {
            
            effTemp = effectiveTemperatureMap[idx];
            effMoisture = effectiveMoistureMap[idx];
        } else if (useBaseClimate) {
            
            effTemp = temperatureMap[idx];
            effMoisture = moistureMap[idx];
        }
        
        bool climateDataAvailable = (useEffectiveClimate || useBaseClimate);
        
        switch (layerType) {
            case 0: 
                
                if (totalHeights[idx] < rules.snowMinTotalHeight) {
                    return false;
                }
                
                if (GeologikConfig::USE_BIOME_RULES && climateDataAvailable && 
                    effTemp > rules.snowMaxTemperature) {
                    return false;
                }
                break;
            
            case 1: 
                
                if (totalHeights[idx] > rules.waterMaxTotalHeight) {
                    return false;
                }
                break;
                
            case 2: 
                
                if (soilDepth[idx] < rules.grassMinSoil) {
                    return false;
                }
                if (totalHeights[idx] > rules.grassMaxTotalHeight) {
                    return false;
                }
                
                if (GeologikConfig::USE_BIOME_RULES && climateDataAvailable) {
                    if (effTemp < rules.grassMinTemperature || 
                        effMoisture < rules.grassMinMoisture) {
                        return false;
                    }
                }
                break;
                
            case 3: 
                
                if (rules.soilExcludesSand) {
                    
                    
                    Section* current = layerMap.top(x, y);
                    while (current != nullptr) {
                        if (current->type == SurfaceType::SAND) {
                            return false; 
                        }
                        current = current->prev;
                    }
                }
                
                
                if (GeologikConfig::USE_BIOME_RULES && climateDataAvailable && 
                    rules.soilMoistureFactor > 0.0f) {
                    thickness *= (0.5 + effMoisture * rules.soilMoistureFactor);
                }

                if (rules.maxSlopeForSoilGrass > 0.0f && idx < static_cast<int>(slopeMap.size())) {
                    if (slopeMap[idx] > rules.maxSlopeForSoilGrass) {
                        return false; 
                    }
                }
                break;
                
            case 4: 
                
                if (rules.sandRequiresLimestone && !hasLimestone[idx]) {
                    return false;
                }
                
                if (totalHeights[idx] > rules.sandMaxTotalHeight) {
                    return false;
                }
                
                if (GeologikConfig::USE_BIOME_RULES && climateDataAvailable) {
                    
                    
                    bool isDesertSand = (effTemp > rules.sandMinTemperature && 
                                        effMoisture < rules.sandMaxMoisture);
                    
                    bool isCoastalSand = hasLimestone[idx];
                    
                    
                    if (!isDesertSand && !isCoastalSand) {
                        return false;
                    }
                }
                break;
            
            case 5: 
                if (totalHeights[idx] > rules.limestoneMaxTotalHeight)
                    return false;
                break;
                
            default:
                
                break;
        }
        
        return true;
    }
    
public:  
    
    

    void calculateSlopeAspect() {
        std::cout << "\n--- Topographische Ableitungen ---\n";
        
        slopeMap.assign(width * height, 0.0f);
        aspectMap.assign(width * height, 0.0f);
        
        
        
        const float pixelSize = GeologikConfig::terrainScale.pixelSize;
        
        
        for (int y = 1; y < height - 1; y++) {
            for (int x = 1; x < width - 1; x++) {
                int idx = y * width + x;
                
                
                float dzdx = (
                    totalHeights[(y-1)*width + (x+1)] * (+1.0f) +
                    totalHeights[(y  )*width + (x+1)] * (+2.0f) +
                    totalHeights[(y+1)*width + (x+1)] * (+1.0f) +
                    totalHeights[(y-1)*width + (x-1)] * (-1.0f) +
                    totalHeights[(y  )*width + (x-1)] * (-2.0f) +
                    totalHeights[(y+1)*width + (x-1)] * (-1.0f)
                ) / 8.0f / pixelSize;  
                
                float dzdy = (
                    totalHeights[(y+1)*width + (x-1)] * (+1.0f) +
                    totalHeights[(y+1)*width + (x  )] * (+2.0f) +
                    totalHeights[(y+1)*width + (x+1)] * (+1.0f) +
                    totalHeights[(y-1)*width + (x-1)] * (-1.0f) +
                    totalHeights[(y-1)*width + (x  )] * (-2.0f) +
                    totalHeights[(y-1)*width + (x+1)] * (-1.0f)
                ) / 8.0f / pixelSize;  
                
                
                float slope_rad = std::atan(std::sqrt(dzdx*dzdx + dzdy*dzdy));
                slopeMap[idx] = slope_rad * 180.0f / 3.14159265f;
                
                
                
                float aspect_rad = std::atan2(dzdy, dzdx);
                float aspect_deg = 90.0f - (aspect_rad * 180.0f / 3.14159265f);
                if (aspect_deg < 0.0f) aspect_deg += 360.0f;
                if (aspect_deg >= 360.0f) aspect_deg -= 360.0f;
                aspectMap[idx] = aspect_deg;
            }
        }
        
        std::cout << "✓ Slope & Aspect berechnet\n";
    }
    
    

    void calculateEffectiveClimate() {
        std::cout << "\n--- Effektive Klimawerte (mit Albedo-Feedback) ---\n";
        
        effectiveTemperatureMap.assign(width * height, 0.0f);
        effectiveMoistureMap.assign(width * height, 0.0f);
        
        const auto& params = GeologikConfig::climateParams;
        
        
        const float ALBEDO_SNOW      = 0.85f;  
        const float ALBEDO_GRASS     = 0.25f;  
        const float ALBEDO_SOIL      = 0.20f;  
        const float ALBEDO_SAND      = 0.40f;  
        const float ALBEDO_STONE     = 0.30f;  
        const float ALBEDO_LIMESTONE = 0.35f;  
        
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                int idx = y * width + x;
                
                
                float baseTemp = temperatureMap[idx];
                float height_m = totalHeights[idx] / 10.0f; 
                
                
                const float tempRange = 40.0f;
                
                
                float lapsePerMeter = params.lapseRate / 1000.0f; 
                float tempDrop = lapsePerMeter * height_m; 
                float tempDropNorm = tempDrop / tempRange; 
                float temp = baseTemp - tempDropNorm;
                
                
                
                float aspect = aspectMap[idx];
                float exposureOffset = std::cos((aspect - 180.0f) * 3.14159265f / 180.0f);
                exposureOffset *= (params.exposureStrength / tempRange); 
                temp += exposureOffset;
                
                
                
                SurfaceType topMaterial = layerMap.surface(x, y);
                
                float albedo = 0.25f; 
                float materialHeight = 0.0f;
                
                
                if (topMaterial == SurfaceType::SNOW) {
                    albedo = ALBEDO_SNOW;
                    materialHeight = layerMap.get_height_of_type(x, y, SurfaceType::SNOW);
                } else if (topMaterial == SurfaceType::WATER) {
                    albedo = 0.06f; 
                } else {
                    
                    SurfaceType terrain = layerMap.get_surface_material(x, y);
                    switch(terrain) {
                        case SurfaceType::GRASS: albedo = ALBEDO_GRASS; break;
                        case SurfaceType::SOIL: albedo = ALBEDO_SOIL; break;
                        case SurfaceType::SAND: albedo = ALBEDO_SAND; break;
                        case SurfaceType::LIMESTONE: albedo = ALBEDO_LIMESTONE; break;
                        case SurfaceType::STONE: albedo = ALBEDO_STONE; break;
                        default: albedo = 0.25f; break;
                    }
                }
                
                
                
                float albedoDelta = albedo - ALBEDO_GRASS;
                
                
                
                float maxAlbedoEffect = 6.0f; 
                float albedoTemp = albedoDelta * (maxAlbedoEffect / (ALBEDO_SNOW - ALBEDO_SOIL));
                
                
                
                if (topMaterial == SurfaceType::SNOW && materialHeight > 0.0f) {
                    float snowCover = std::min(materialHeight / 200.0f, 1.0f); 
                    albedoTemp *= snowCover; 
                }
                
                temp -= albedoTemp / tempRange; 
                
                effectiveTemperatureMap[idx] = std::clamp(temp, 0.0f, 1.0f);
                
                
                float baseMoisture = moistureMap[idx];
                
                
                
                float windDir = windDirectionMap[idx] * 360.0f; 
                float angleDiff = std::abs(aspect - windDir);
                if (angleDiff > 180.0f) angleDiff = 360.0f - angleDiff;
                
                float orographicFactor = 1.0f;
                float slope = slopeMap[idx];
                
                if (slope > 10.0f) { 
                    if (angleDiff < 90.0f) {
                        
                        float luvStrength = (1.0f - angleDiff / 90.0f) * (slope / 90.0f);
                        orographicFactor = 1.0f + params.orographicStrength * luvStrength;
                    } else {
                        
                        float leeStrength = ((angleDiff - 90.0f) / 90.0f) * (slope / 90.0f);
                        orographicFactor = 1.0f - params.orographicStrength * leeStrength * 0.5f;
                    }
                }
                
                orographicFactor = std::clamp(orographicFactor, 0.5f, 1.5f);
                effectiveMoistureMap[idx] = std::clamp(baseMoisture * orographicFactor, 0.0f, 1.0f);
            }
        }
        
        std::cout << "✓ Effektive Temperatur & Feuchtigkeit berechnet\n";
        std::cout << "  Lapse Rate: " << params.lapseRate << " °C/km\n";
        std::cout << "  Wind: Regionale Variation (0-360°, aus Wind Direction Map)\n";
    }
    
    

    void printStatistics() {
        std::cout << "\n--- Terrain-Statistiken ---\n";
        
        
        double minHeight = 1e9, maxHeight = -1e9, avgHeight = 0.0;
        for (double h : totalHeights) {
            minHeight = std::min(minHeight, h);
            maxHeight = std::max(maxHeight, h);
            avgHeight += h;
        }
        avgHeight /= totalHeights.size();
        
        std::cout << "Höhe: Min=" << (minHeight/10.0) << "m, Max=" << (maxHeight/10.0) 
                  << "m, Avg=" << (avgHeight/10.0) << "m\n";
        
        
        std::cout << "\nLayer-Verteilung:\n";
        for (int type = 0; type < 8; type++) {
            int count = 0;
            for (int y = 0; y < height; y++) {
                for (int x = 0; x < width; x++) {
                    Section* current = layerMap.top(x, y);
                    while (current != nullptr) {
                        if (current->type == static_cast<SurfaceType>(type)) {
                            count++;
                        }
                        current = current->prev;
                    }
                }
            }
            if (count > 0) {
                double percentage = (count * 100.0) / (width * height);
                std::cout << "  " << Surface::typeNames[type] << ": " 
                          << count << " (" << percentage << "%)\n";
            }
        }
    }
    
    

    void printMapStatistics() {
        std::cout << "\n--- Map-Statistiken (für Normalisierung) ---\n";
        
        auto printStats = [](const std::string& name, const std::vector<float>& map) {
            if (map.empty()) return;
            float minVal = *std::min_element(map.begin(), map.end());
            float maxVal = *std::max_element(map.begin(), map.end());
            std::cout << name << ": Min=" << minVal << ", Max=" << maxVal 
                      << " (Range=" << (maxVal - minVal) << ")\n";
        };
        
        printStats("Moisture (Basis)     ", moistureMap);
        printStats("Temperature (Basis)  ", temperatureMap);
        printStats("Moisture (Effektiv)  ", effectiveMoistureMap);
        printStats("Temperature (Effektiv)", effectiveTemperatureMap);
        printStats("Slope                ", slopeMap);
        printStats("Aspect               ", aspectMap);
    }
};

