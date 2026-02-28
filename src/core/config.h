// Zentrale Konfigurationskonstanten für die gesamte Anwendung.
// Alle Werte sind als constexpr definiert – keine Laufzeitkosten, vollständig
// überschreibbar über die UI (via AppState / TerrainGenParams).
#pragma once

#include <cstdint>

namespace Config {
    
    
    
    // Normalisierter Temperaturbereich für die Anzeige in Grad Celsius.
    constexpr float TEMP_MIN_C = -10.0f;
    constexpr float TEMP_MAX_C =  30.0f;

    
    namespace Window {
        constexpr int WIDTH         = 1280;
        constexpr int HEIGHT        =  720;
        constexpr const char* TITLE = "Hydraulic Erosion Simulation";
    }
    
    
    namespace OpenGL {
        constexpr int MAJOR_VERSION        = 4;
        constexpr int MINOR_VERSION        = 6;
        constexpr const char* GLSL_VERSION = "#version 460";
        constexpr int SHADER_LOG_SIZE      = 512;
    }
    
    namespace Rendering {
        
        constexpr float CLEAR_COLOR_R = 0.1f;
        constexpr float CLEAR_COLOR_G = 0.1f;
        constexpr float CLEAR_COLOR_B = 0.15f;
        constexpr float CLEAR_COLOR_A = 1.0f;
    }
    
    
    namespace Camera {
        
        constexpr float INITIAL_DISTANCE     = 200.0f;
        constexpr float INITIAL_PITCH        =  50.0f;  
        constexpr float INITIAL_YAW          =  25.0f;  
        
        
        constexpr float MIN_DISTANCE         =    50.0f;
        constexpr float MAX_DISTANCE         = 10000.0f;
        constexpr float ZOOM_STEP            =     5.0f;
        constexpr float ROTATION_SENSITIVITY =     0.5f;
        
        
        constexpr float DISTANCE_MULTIPLIER  =     1.5f;  
        
        
        constexpr float PITCH_MIN            = -89.0f; 
        constexpr float PITCH_MAX            =  89.0f; 
        
        
        constexpr float YAW_MIN              =   0.0f;
        constexpr float YAW_MAX              = 360.0f;
        
        
        constexpr float OFFSET_STEP          =   5.0f;  
        
        
        constexpr float FOV                  = 45.0f;
        constexpr float NEAR_PLANE           = 0.1f;
        constexpr float FAR_PLANE            = 10000.0f;
    }
    
    
    namespace Terrain {
        
        constexpr int MIN_SIZE  =   16;
        constexpr int MAX_SIZE  = 2048; 
        constexpr int SIZE_STEP =   16; 
        
        
        constexpr int DEFAULT_WIDTH  =  512;
        constexpr int DEFAULT_HEIGHT =  512;
        
        
        constexpr int MIN_SEED = 0;
        constexpr int MAX_SEED = 99999;
    }
    
    
    namespace Geologik {
        
        constexpr float MIN_INITIAL_INFLUENCE     = 0.25f;  
        constexpr float MAX_INITIAL_INFLUENCE     = 0.75f;  
        constexpr float DEFAULT_INITIAL_INFLUENCE =  0.5f;  
        
        constexpr float MIN_SCALE_GRADIENT        = 0.25f;  
        constexpr float MAX_SCALE_GRADIENT        = 0.75f;  
        constexpr float DEFAULT_SCALE_GRADIENT    =  0.5f;  
        
        constexpr uint32_t DEFAULT_SEED           = 12345;  
    }
    
    
    namespace Erosion {
        
        constexpr float DEFAULT_RAIN_AMOUNT        =  5.0f; 
        constexpr float MIN_RAIN_AMOUNT            =  1.0f;
        constexpr float MAX_RAIN_AMOUNT            = 50.0f;
        
        
        constexpr float DEFAULT_EVAPORATION_AMOUNT =  1.0f; 
        constexpr float MIN_EVAPORATION_AMOUNT     =  0.0f;
        constexpr float MAX_EVAPORATION_AMOUNT     = 10.0f;
        
        
        constexpr float DEFAULT_BASE_EVAPORATION   =  0.05f; 
        constexpr float MIN_BASE_EVAPORATION       =  0.0f;
        constexpr float MAX_BASE_EVAPORATION       =  1.0f;  
        
        
        constexpr float DEFAULT_MELT_RATE          = 0.02f; 
        constexpr float MIN_MELT_RATE              =  0.0f;
        constexpr float MAX_MELT_RATE              =  1.0f;
        
        
        constexpr float DEFAULT_EROSION_STRENGTH   = 0.5f;  
        constexpr float DEFAULT_WATER_FLOW_RATE    = 0.5f;  
        constexpr float MIN_EROSION_STRENGTH       = 0.1f;
        constexpr float MAX_EROSION_STRENGTH       = 5.0f;
        constexpr float MIN_WATER_FLOW_RATE        = 0.1f;
        constexpr float MAX_WATER_FLOW_RATE        = 1.0f;
        
        
        constexpr float DEFAULT_MOISTURE_EROSION_FACTOR = 0.2f;   
        constexpr float DEFAULT_TEMP_EVAPORATION_FACTOR = 0.5f;   
        constexpr float MIN_CLIMATE_FACTOR              = 0.0f;
        constexpr float MAX_MOISTURE_EROSION_FACTOR     = 1.0f;
        constexpr float MAX_TEMP_EVAPORATION_FACTOR     = 3.0f;
        
        
        
        
        // Schnee aufgrund von Fehlverhalten aktuell nicht in der Simulation unterstützt
        
        constexpr float DEFAULT_SNOW_FALL_THRESHOLD = 0.00f;
        constexpr float DEFAULT_SNOW_MELT_THRESHOLD = 0.00f;    
        constexpr float DEFAULT_SNOW_TEMP_THRESHOLD = DEFAULT_SNOW_FALL_THRESHOLD; 
        constexpr float DEFAULT_SNOW_MELT_RATE      = 1.00f;    
        constexpr float MIN_SNOW_TEMP_THRESHOLD     = 0.0f;
        constexpr float MAX_SNOW_TEMP_THRESHOLD     = 1.0f;
        constexpr float MIN_SNOW_MELT_RATE          = 0.0f;
        constexpr float MAX_SNOW_MELT_RATE          = 0.5f;     
        constexpr float DEFAULT_SNOW_CRITICAL_SLOPE    = 0.45f;  
        constexpr uint32_t DEFAULT_MAX_SNOW_PER_TILE   = 100u;  
        constexpr float DEFAULT_SNOW_FLOW_MAX_FRACTION = 0.01f; 
        constexpr float SNOW_DENSITY_RATIO             = 0.1f;  

        
        constexpr float DEPOSITION_SLOPE               = 0.1f;  
        constexpr float WATER_EROSION_BOOST_THRESHOLD  =  5.0f; 
        constexpr float WATER_EROSION_MAX_BOOST        = 2.0f;  
        constexpr uint32_t WATER_FLOW_HEIGHT_DIVISOR   = 1u;    

        
        constexpr float RAIN_RANDOM_BASE               = 0.8f;  
        constexpr float RAIN_RANDOM_RANGE              = 0.4f;  
        
        
        
        
        
        
        
        

        
        constexpr int DEFAULT_RAIN_INTERVAL = 50;   
        constexpr int MIN_RAIN_INTERVAL     =  0;   
        constexpr int MAX_RAIN_INTERVAL     = 200;  
        
        
        constexpr float DEFAULT_MANUAL_MELT_RATE    = 0.1f;   
        constexpr float DEFAULT_MANUAL_EVAP_AMOUNT  = 5.0f;   
        constexpr float MANUAL_MELT_TEMP_BOOST      = 1.0f;   
        constexpr float MANUAL_EVAP_TEMP_BOOST      = 1.0f;   
        
        constexpr int DEFAULT_TOPO_INTERVAL = 10;   
        constexpr int MIN_TOPO_INTERVAL     =  1;   
        constexpr int MAX_TOPO_INTERVAL     = 50;   
        
        constexpr int DEFAULT_MESH_INTERVAL = 5;    
        constexpr int MIN_MESH_INTERVAL     = 1;    
        constexpr int MAX_MESH_INTERVAL     = 30;   
        
        
        constexpr bool DEFAULT_AUTO_UPDATE_CLIMATE = true;   
        constexpr int  DEFAULT_CLIMATE_UPDATE_INTERVAL = 100; 
        constexpr int  MIN_CLIMATE_UPDATE_INTERVAL = 10;      
        constexpr int  MAX_CLIMATE_UPDATE_INTERVAL = 500;     
    }
    
    
    namespace Visualization {
        
        constexpr float MIN_SCALE                   = 0.001f;
        constexpr float MAX_SCALE                   =  10.0f;
        constexpr float DEFAULT_AUTO_SCALE_AT_REF    =  0.01f;  
        constexpr int   DEFAULT_AUTO_SCALE_REFERENCE_DIM  =   512;  
        
        
        constexpr float DEFAULT_SLICE        = 999999.0f;  
        constexpr bool SLICE_ENABLED_DEFAULT =     false;
        
        
        constexpr int MIN_EROSION_SPEED     =   1;    
        constexpr int MAX_EROSION_SPEED     = 100;    
        constexpr int DEFAULT_EROSION_SPEED =  10;    
        
        
        constexpr bool AUTO_NORMALIZE_MOISTURE      = false;  
        constexpr bool AUTO_NORMALIZE_TEMPERATURE   = false;  
        constexpr bool AUTO_NORMALIZE_MOISTURE_EFF  = true;   
        constexpr bool AUTO_NORMALIZE_TEMPERATURE_EFF = true; 
        constexpr bool AUTO_NORMALIZE_SLOPE         = true;   
    }
}

