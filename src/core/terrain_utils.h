#pragma once

#include "layer_map.h"
#include "config.h"
#include "../rendering/vertexpool.h"
#include <algorithm>
#include <cmath>

// Hilfs-Berechnungen rund um das Terrain (Höhenbereich, Skalierung, Kameradistanz).
// Alle Funktionen sind zustandslos und parameterabhängig – kein globaler State.
namespace TerrainUtils {
    
    
    
    

    struct HeightRange {
        float min;
        float max;
        
        HeightRange() : min(0.0f), max(0.0f) {}
        HeightRange(float _min, float _max) : min(_min), max(_max) {}
        
        float range() const { return max - min; }
    };
    
    // Iteriert über alle Kacheln und berechnet globales Höhenminimum und -maximum.
    inline HeightRange calculateHeightRange(const LayerMap& lmap) {
        HeightRange range{999999.0f, 0.0f};
        auto dim = lmap.getDimensions();
        
        for(int x = 0; x < dim.x; x++) {
            for(int y = 0; y < dim.y; y++) {
                float h = static_cast<float>(lmap.height(x, y));
                range.min = std::min(range.min, h);
                range.max = std::max(range.max, h);
            }
        }
        
        return range;
    }
    
    // Berechnet einen Skalierungsfaktor so dass ein 512×512-Terrain
    // bei Scale = DEFAULT_AUTO_SCALE_AT_REF gut ins Fenster passt.
    inline float calculateAutoScale(int terrainWidth, int terrainHeight) {
        float terrainSize  = static_cast<float>(std::max(terrainWidth, terrainHeight));
        float referenceDim = static_cast<float>(Config::Visualization::DEFAULT_AUTO_SCALE_REFERENCE_DIM);
        float referenceScale = Config::Visualization::DEFAULT_AUTO_SCALE_AT_REF;
        return referenceScale * (terrainSize / referenceDim);
    }
    
    // Rundet einen Wert auf die nächste Zweierpotenz aus dem vordefinierten Set [16..2048].
    inline int roundToPowerOf2(int val) {
        constexpr int powers[] = {16, 32, 64, 128, 256, 512, 1024, 2048};
        constexpr int numPowers = sizeof(powers) / sizeof(powers[0]);
        
        int closest = powers[0];
        int minDiff = std::abs(val - powers[0]);
        
        for (int i = 1; i < numPowers; i++) {
            int diff = std::abs(val - powers[i]);
            if (diff < minDiff) {
                minDiff = diff;
                closest = powers[i];
            }
        }
        
        return closest;
    }
    
    // Schätzt eine initiale Kameradistanz als Vielfaches der Terrain-Diagonale.
    inline float calculateCameraDistance(int terrainWidth, int terrainHeight, 
                                        float multiplier = Config::Camera::DISTANCE_MULTIPLIER) {
        float terrainDiagonal = std::sqrt(terrainWidth * terrainWidth + terrainHeight * terrainHeight);
        return terrainDiagonal * multiplier;
    }
    
} 

