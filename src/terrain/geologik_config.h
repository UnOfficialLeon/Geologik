// Globale Konfigurationsstrukturen für die Terrain-Generierung.
//
// Alle Felder sind als inline-Variablen definiert und werden von der UI über
// applyTerrainParamsToConfig() vor jeder Terrain-Neugeneration gesetzt.
// Die LAYER_RANGES und Klima-Parameter steuern Noise-Generierung, Biom-Zuweisung
// und das physikalische Klima-Modell.
#pragma once

#include <cstdint>

namespace GeologikConfig {
    
    // Noise-Konfiguration eines einzelnen Layers oder einer Klimakarte.
    // initialInfluence: Gewicht des Elternwerts in der ersten Rekursionsstufe.
    // scaleGradient:    Wie schnell der Elternwert dominanter wird (0 = sofort, 1 = langsam).
    struct LayerNoiseParams {
        float initialInfluence;    
        float scaleGradient;       
        uint32_t seedOffset;       
        
        LayerNoiseParams(float initial = 0.15f, float gradient = 0.5f, uint32_t offset = 0)
            : initialInfluence(initial), scaleGradient(gradient), seedOffset(offset) {}
    };
    
    // Steuert, ob ein Layer nur innerhalb einer per Noise definierten Region generiert wird.
    // Ermöglicht z.B. auf geographisch beschränkte Sandwüsten oder Kalksteinformationen.
    struct RegionMapParams {
        bool useRegionMap;            
        float regionThreshold;        
        LayerNoiseParams noiseParams; 
        
        RegionMapParams(bool use = false, float threshold = 0.3f, 
                       float initial = 0.6f, float gradient = 0.4f, uint32_t offset = 10000)
            : useRegionMap(use), regionThreshold(threshold), 
              noiseParams(initial, gradient, offset) {}
    };
    
    // Definiert Höhenbereich, Noise-Parameter und Region-Map-Steuerung für einen einzelnen Layer.
    struct LayerRange {
        int32_t minHeight;         
        int32_t maxHeight;         
        bool enabled;              
        LayerNoiseParams noiseParams;    
        RegionMapParams regionParams;    
        
        LayerRange(int32_t min = 0, int32_t max = 0, bool en = true,
                   float initial = 0.15f, float gradient = 0.5f, uint32_t seedOff = 0) 
            : minHeight(min), maxHeight(max), enabled(en), 
              noiseParams(initial, gradient, seedOff), regionParams() {}
    };
    
    
    
    
    // Layer-Konfigurationen, indiziert nach SurfaceType (0=Schnee bis 7=Grundgestein).
    // Layer 0 und 1 (Schnee, Wasser) werden nicht generiert; sie entstehen durch Simulation.
    inline LayerRange LAYER_RANGES[8] = {
        LayerRange(-    50,   100, false, 0.15f, 0.5f, 7000),  // 0: Schnee   (von Simulation erzeugt)
        LayerRange(-   100,   100, false, 0.15f, 0.5f, 6000),  // 1: Wasser   (von Simulation erzeugt)
        LayerRange(      0,    10,  true,  0.3f, 0.7f, 5000),  // 2: Gras
        LayerRange(-    90,   200,  true,  0.3f, 0.7f, 4000),  // 3: Boden
        LayerRange(-   100,   500,  true,  0.4f, 0.6f, 3000),  // 4: Sand
        LayerRange(-  2000,  2000,  true,  0.6f, 0.4f, 2000),  // 5: Kalkstein
        LayerRange(    100, 40000,  true,  0.4f, 0.5f, 1000),  // 6: Stein
        LayerRange(     50,   300,  true,  0.7f, 0.3f,    0)   // 7: Grundgestein
    };
    
    
    
    // Regeln, wann ein Biom auf einer Kachel generiert wird (Temperatur, Feuchte, Gefälle).
    struct BiomeRules {
        
        bool sandRequiresLimestone     =   false;   
        double sandMaxTotalHeight      =  10000.0;   
            
        
        bool soilExcludesSand          =    true;   
            
        
        double grassMinSoil            =     5.0;   
        double grassMaxTotalHeight     = 13000.0;   
        
        
        double maxSlopeForSoilGrass    =    35.0;   

        
        double limestoneMaxTotalHeight = 13000.0;   

        
        
        double waterMaxTotalHeight     =  5000.0;   

        
        double snowMinTotalHeight      = 14000.0;   
        
        
        
        
        
        float grassMinTemperature      =    0.2f;  
        float grassMinMoisture         =    0.25f;  
        
        
        float snowMaxTemperature       =     0.2f;  
        
        
        float soilMoistureFactor       =     0.5f;  
        
        
        float sandMinTemperature       =     0.4f;  
        float sandMaxMoisture          =     0.6f;  
    };
    
    inline BiomeRules biomeRules;
    
    
    inline void setupRegionMaps() {
        
        LAYER_RANGES[5].regionParams.useRegionMap    = true;
        LAYER_RANGES[5].regionParams.regionThreshold = 0.55f;
        LAYER_RANGES[5].regionParams.noiseParams     = LayerNoiseParams(0.4f, 0.6f, 15000);
        
        
        LAYER_RANGES[4].regionParams.useRegionMap    = true;
        LAYER_RANGES[4].regionParams.regionThreshold = 0.55f;
        LAYER_RANGES[4].regionParams.noiseParams     = LayerNoiseParams(0.5f, 0.5f, 14000);
        
        
        LAYER_RANGES[3].regionParams.useRegionMap    = true;
        LAYER_RANGES[3].regionParams.regionThreshold = 0.4f;
        LAYER_RANGES[3].regionParams.noiseParams     = LayerNoiseParams(0.4f, 0.6f, 13000);
    }
    
    
    inline uint32_t globalSeed = 12345;
    
    
    
    
    // Reihenfolge der Layer-Generierung: von unten nach oben (Grundgestein zuerst).
    inline int GENERATION_ORDER[8] = {
        7,  // Grundgestein
        6,  // Stein
        5,  // Kalkstein
        4,  // Sand
        3,  // Boden
        2,  // Gras
        1,  // Wasser (Simulation)
        0   // Schnee  (Simulation)
    };
    
    
    inline bool USE_BIOME_RULES = true;
    
    
    
    inline LayerNoiseParams moistureNoiseParams(0.6f, 0.4f, 50000);
    
    
    inline LayerNoiseParams temperatureNoiseParams(0.7f, 0.3f, 60000);
    
    
    
    inline LayerNoiseParams windDirectionNoiseParams(0.6f, 0.4f, 70000);
    
    
    struct TerrainScaleParams {
        float pixelSize = 100.0f;  
                                    
                                    
                                    
    };
    
    inline TerrainScaleParams terrainScale;
    
    // Physikalisches Klima-Modell: Höhenabhängigkeit, Wind und orographischer Effekt.
    struct ClimateModelParams {
        float lapseRate          =  10.0f;   // Temperaturabnahme pro 1000 dm Höhe (normalisiert)
        float exposureStrength   =   2.0f;   // Stärke des Windausgesetztheit-Effekts auf Feuchte
        float windDirection      = 270.0f;   // Vorherrschende Windrichtung in Grad (0=N, 90=O)
        float orographicStrength =   0.3f;   // Wie stark Berge den Regen-Schatten erzeugen
    };
    
    inline ClimateModelParams climateParams;
    
    
    struct SlopeVisualizationParams {
        float flatThreshold    = 15.0f;  
        float moderateThreshold = 30.0f;  
        float steepThreshold    = 45.0f;  
        
    };
    
    inline SlopeVisualizationParams slopeViz;
}

