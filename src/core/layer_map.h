// Kern-Datenstruktur des Terrains.
//
// Jede Kachel (x,y) wird als verkettete Liste von Section-Objekten gespeichert,
// von oben nach unten. Die Liste repräsentiert die vertikale Schichtenfolge
// (Schnee -> Wasser -> Gras -> Boden -> Sand -> Kalkstein -> Stein -> Grundgestein).
//
// Sections werden über einen SectionPool verwaltet, um Heap-Allokationen während
// der Simulation zu vermeiden.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cmath>
#include <vector>
#include <deque>
#include <iostream>
#include <fstream>
#include <string>
#include <algorithm>
#include <glm/glm.hpp>
#include "../terrain/geologik_config.h"  

enum class SurfaceType : uint8_t {
    SNOW = 0,
    WATER = 1,
    GRASS = 2,
    SOIL = 3,
    SAND = 4,
    LIMESTONE = 5,
    STONE = 6,
    BEDROCK = 7  
};

namespace Surface {
    inline const char* typeNames[] = {
        "Snow",
        "Water",
        "Grass",
        "Soil",
        "Sand",
        "Limestone",
        "Stone",
        "Bedrock"
    };
}

// Ein vertikaler Abschnitt einer Terrainschicht.
// Sections bilden eine doppelt verkettete Liste pro Kachel (top -> bottom).
struct Section {
    Section* next = nullptr;      // Nächste (höhere) Section, nullptr = oberstes Layer
    Section* prev = nullptr;      // Vorherige (tiefere) Section, nullptr = unterstes Layer
    
    SurfaceType type = SurfaceType::BEDROCK;  // Materialtyp dieser Schicht
    double size = 0.0;            // Höhe der Schicht in Dezimetern
    double floor = 0.0;           // Höhe der Unterkante über dem Boden (dm)
    double saturation = 0.0;      // Reserviert (aktuell ungenutzt)
    
    
    Section() {}
    Section(double s, SurfaceType t) : type(t), size(s) {}
    
    
    void reset() {
        next = nullptr;
        prev = nullptr;
        type = SurfaceType::BEDROCK;
        size = 0.0;
        floor = 0.0;
        saturation = 0.0;
    }
};

// Feststehender Object-Pool für Section-Instanzen.
// Verhindert Heap-Allokationen während der Simulation und verbessert Cache-Lokalität.
class SectionPool {
private:
    int size;                    // Gesamtkapazität des Pools
    Section* start = nullptr;    // Beginn des allokierten Arrays
    std::deque<Section*> free;   // Verfügbare (ungenutzte) Slots
    
public:
    SectionPool() : size(0) {}
    
    SectionPool(const int N) : size(0) {
        reserve(N);
    }
    
    ~SectionPool() {
        free.clear();
        delete[] start;
    }
    
    
    void reserve(const int N) {
        start = new Section[N];
        for(int i = 0; i < N; i++)
            free.push_front(start + i);
        size = N;
    }
    
    // Holt eine Section aus dem Pool (Placement-New mit beliebigen Argumenten).
    // Gibt nullptr zurück und schreibt eine Fehlermeldung, wenn der Pool erschöpft ist.
    template<typename... Args>
    Section* get(Args&&... args) {
        if(free.empty()) {
            std::cerr << "Memory Pool Out-Of-Elements" << std::endl;
            return nullptr;
        }
        
        Section* E = free.back();
        try { 
            new (E) Section(std::forward<Args>(args)...); 
        }
        catch(...) { 
            throw; 
        }
        free.pop_back();
        return E;
    }
    
    // Gibt eine Section an den Pool zurück. reset() setzt alle Felder zurück.
    void unget(Section* E) {
        if(E == nullptr)
            return;
        E->reset();
        free.push_front(E);
    }
    
    void reset() {
        free.clear();
        for(int i = 0; i < size; i++)
            free.push_front(start + i);
    }
    
    
    int count() const {
        return size - static_cast<int>(free.size());
    }
};

class LayerMap {
private:
    Section** dat = nullptr;  // Spalte-für-Zeile-Array der Kachel-Listen-Köpfe
    
public:
    struct Dimensions {
        int x;
        int y;
        
        Dimensions() : x(0), y(0) {}
        Dimensions(int _x, int _y) : x(_x), y(_y) {}
    };
    
    Dimensions dim;              // Breite und Höhe des Terrains in Kacheln
    SectionPool pool;            // Gemeinsamer Speicherpool aller Sections
    
    
    unsigned int* vertexSection = nullptr;
    
    LayerMap() {}
    ~LayerMap() {
        if(dat != nullptr)
            delete[] dat;
    }
    
    
    void initialize(Dimensions _dim) {
        dim = _dim;
        
        
        pool.reset();
        
        
        if(dat != nullptr) 
            delete[] dat;
            
        dat = new Section*[dim.x * dim.y];
        
        
        for(int i = 0; i < dim.x; i++)
            for(int j = 0; j < dim.y; j++)
                dat[i * dim.y + j] = nullptr;
    }
    
    
    
    // Liefert die oberste Section einer Kachel oder nullptr wenn leer.
    Section* top(int x, int y) const {
        if(x < 0 || x >= dim.x || y < 0 || y >= dim.y)
            return nullptr;
        return dat[x * dim.y + y];
    }
    
    // Liefert den Materialtyp der obersten (sichtbaren) Schicht.
    SurfaceType surface(int x, int y) const {
        if(dat[x * dim.y + y] == nullptr)
            return SurfaceType::BEDROCK;  
        return dat[x * dim.y + y]->type;
    }
    
    // Gesamthöhe aller Schichten einschließlich Wasser und Schnee.
    double height(int x, int y) const {
        if(dat[x * dim.y + y] == nullptr)
            return 0.0;
        return (dat[x * dim.y + y]->floor + dat[x * dim.y + y]->size);
    }
    
    // Terrainhöhe ohne Wasser und Schnee (für Erosionsberechnungen).
    double get_terrain_height(int x, int y) const {
        if(x < 0 || x >= dim.x || y < 0 || y >= dim.y)
            return 0.0;
        
        Section* current = dat[x * dim.y + y];
        
        
        while(current != nullptr) {
            if(current->type != SurfaceType::WATER && current->type != SurfaceType::SNOW) {
                
                return current->floor + current->size;
            }
            current = current->prev;
        }
        
        
        return 0.0;
    }
    
    // Gibt den Materialtyp der ersten nicht-fluiden Schicht von oben zurück.
    SurfaceType get_surface_material(int x, int y) const {
        if(x < 0 || x >= dim.x || y < 0 || y >= dim.y)
            return SurfaceType::BEDROCK;
        
        Section* current = dat[x * dim.y + y];
        
        
        while(current != nullptr) {
            if(current->type != SurfaceType::WATER && current->type != SurfaceType::SNOW) {
                
                return current->type;
            }
            current = current->prev;
        }
        
        
        return SurfaceType::BEDROCK;
    }
    
    
    double get_water_height(int x, int y) const {
        if(x < 0 || x >= dim.x || y < 0 || y >= dim.y)
            return 0.0;
        
        Section* current = dat[x * dim.y + y];
        
        
        while(current != nullptr) {
            if(current->type == SurfaceType::WATER) {
                return current->size;
            }
            current = current->prev;
        }
        
        return 0.0;
    }
    
    // Summiert die Höhe aller Sections desselben Typs (z.B. für GPU-Sync).
    double get_height_of_type(int x, int y, SurfaceType type) const {
        if(x < 0 || x >= dim.x || y < 0 || y >= dim.y)
            return 0.0;
        
        Section* current = dat[x * dim.y + y];
        double totalHeight = 0.0;
        
        
        while(current != nullptr) {
            if(current->type == type) {
                totalHeight += current->size;
            }
            current = current->prev;
        }
        
        return totalHeight;
    }
    
    
    void clear(int x, int y) {
        if(x < 0 || x >= dim.x || y < 0 || y >= dim.y)
            return;
        
        Section* current = dat[x * dim.y + y];
        
        while(current != nullptr) {
            Section* next = current->prev;
            pool.unget(current);
            current = next;
        }
        
        dat[x * dim.y + y] = nullptr;
    }
    
    
    
    void remove_type(int x, int y, SurfaceType type, double amount) {
        if(x < 0 || x >= dim.x || y < 0 || y >= dim.y || amount <= 0.0)
            return;
        
        double remaining = amount;
        Section* current = dat[x * dim.y + y];
        
        
        while(current != nullptr && remaining > 0.01) {  
            Section* next = current->prev;
            
            if(current->type == type) {
                double toRemove = std::min(remaining, current->size);
                current->size -= toRemove;
                remaining -= toRemove;
                
                
                if(current->size <= 0.01) {
                    
                    Section* above = dat[x * dim.y + y];
                    Section* prevAbove = nullptr;
                    
                    while(above != nullptr && above != current) {
                        prevAbove = above;
                        above = above->prev;
                    }
                    
                    
                    if(prevAbove == nullptr) {
                        
                        dat[x * dim.y + y] = current->prev;
                        if(dat[x * dim.y + y] != nullptr)
                            dat[x * dim.y + y]->next = nullptr;
                    } else {
                        prevAbove->prev = current->prev;
                        if(current->prev != nullptr)
                            current->prev->next = prevAbove;
                    }
                    
                    pool.unget(current);
                }
            }
            
            current = next;
        }
    }
    
    
    
    
    Dimensions getDimensions() const {
        return dim;
    }
    
    // Berechnet die Flächennormale der Kachel über Finite-Differenzen
    // auf Basis der Randkacheln (Sobel-artiger Ansatz).
    void normal(int x, int y, double& nx, double& ny, double& nz) const {
        
        double hL = (x > 0) ? height(x - 1, y) : height(x, y);
        double hR = (x < dim.x - 1) ? height(x + 1, y) : height(x, y);
        double hD = (y > 0) ? height(x, y - 1) : height(x, y);
        double hU = (y < dim.y - 1) ? height(x, y + 1) : height(x, y);
        
        
        
        nx = -(hR - hL);
        ny = -(hU - hD);
        nz = 2.0;
        
        
        double len = std::sqrt(nx*nx + ny*ny + nz*nz);
        if(len > 0.0) {
            nx /= len;
            ny /= len;
            nz /= len;
        }
    }
    
    
    glm::vec3 normal(int x, int y) const {
        double nx, ny, nz;
        normal(x, y, nx, ny, nz);
        return glm::vec3(static_cast<float>(nx), static_cast<float>(ny), static_cast<float>(nz));
    }
    
    
    
    
    void add(int x, int y, Section* E) {
        
        if(E == nullptr)
            return;
            
        
        if(E->size <= 0) {
            pool.unget(E);
            return;
        }
        
        
        if(dat[x * dim.y + y] == nullptr) {
            dat[x * dim.y + y] = E;
            return;
        }
        
        
        if(dat[x * dim.y + y]->type == E->type) {
            dat[x * dim.y + y]->size += E->size;
            pool.unget(E);
            return;
        }
        
        
        dat[x * dim.y + y]->next = E;
        E->prev = dat[x * dim.y + y];
        E->floor = height(x, y);
        dat[x * dim.y + y] = E;
    }
    
    
    double remove(int x, int y, double h) {
        
        if(dat[x * dim.y + y] == nullptr)
            return 0.0;
            
        
        if(dat[x * dim.y + y]->size <= 0.0) {
            Section* E = dat[x * dim.y + y];
            dat[x * dim.y + y] = E->prev;  
            if(dat[x * dim.y + y] != nullptr)
                dat[x * dim.y + y]->next = nullptr;
            pool.unget(E);
            return 0.0;
        }
        
        
        if(h <= 0.0)
            return 0.0;
            
        
        double diff = h - dat[x * dim.y + y]->size;
        dat[x * dim.y + y]->size -= h;
        
        
        if(diff >= 0.0) {
            Section* E = dat[x * dim.y + y];
            dat[x * dim.y + y] = E->prev;  
            if(dat[x * dim.y + y] != nullptr)
                dat[x * dim.y + y]->next = nullptr;
            pool.unget(E);
            return diff;  
        }
        
        return 0.0;
    }
    
    
    
    
    
    
    glm::vec3 temperatureToColor(float temp) const {
        
        const glm::vec3 colors[] = {
            glm::vec3(0.0f, 0.2f, 0.8f),   
            glm::vec3(0.4f, 0.6f, 1.0f),   
            glm::vec3(0.6f, 0.9f, 0.4f),   
            glm::vec3(1.0f, 0.7f, 0.0f),   
            glm::vec3(0.8f, 0.1f, 0.0f)    
        };
        const float positions[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
        
        
        int idx = 0;
        while (idx < 4 && temp > positions[idx+1]) ++idx;
        
        float t = (temp - positions[idx]) / (positions[idx+1] - positions[idx]);
        return glm::mix(colors[idx], colors[idx+1], t);
    }

    glm::vec3 moistureToColor(float moisture) const {
        
        
        if (moisture < 0.5f) {
            float t = moisture * 2.0f;
            return glm::mix(glm::vec3(0.8f, 0.6f, 0.2f),  
                            glm::vec3(0.3f, 0.8f, 0.3f),  
                            t);
        } else {
            float t = (moisture - 0.5f) * 2.0f;
            return glm::mix(glm::vec3(0.3f, 0.8f, 0.3f),  
                            glm::vec3(0.0f, 0.4f, 0.8f),  
                            t);
        }
    }
    
    
    glm::vec3 getColorForType(SurfaceType type) const {
        const glm::vec3 LAYER_COLORS[8] = {
            glm::vec3(1.0f, 1.0f, 1.0f),    
            glm::vec3(0.2f, 0.4f, 0.8f),    
            glm::vec3(0.3f, 0.7f, 0.3f),    
            glm::vec3(0.55f, 0.35f, 0.2f),  
            glm::vec3(0.9f, 0.8f, 0.5f),    
            glm::vec3(0.7f, 0.7f, 0.6f),    
            glm::vec3(0.5f, 0.5f, 0.5f),    
            glm::vec3(0.3f, 0.3f, 0.3f)     
        };
        int idx = static_cast<int>(type);
        if(idx >= 0 && idx < 8)
            return LAYER_COLORS[idx];
        return glm::vec3(0.5f);
    }
    
    
    
    
    template<typename VertexPoolType>
    void updateVertex(int x, int y, VertexPoolType& vertexpool, float SCALE, float SLICE) {
        if(x < 0 || x >= dim.x || y < 0 || y >= dim.y) return;
        
        Section* topSection = dat[x * dim.y + y];
        
        
        double realHeight = topSection ? (topSection->floor + topSection->size) : 0.0;
        double scaledHeight = realHeight * SCALE;
        
        glm::vec3 pos, color, norm;
        int surfType = 0;
        
        
        bool sliceActive = (SLICE < 999999.0f);
        
        
        float centerOffsetX = dim.x * 0.5f;
        float centerOffsetY = dim.y * 0.5f;
        
        if(sliceActive && scaledHeight > SLICE) {
            
            double sliceHeightInDm = SLICE / SCALE;  
            
            Section* current = topSection;
            while(current != nullptr && current->floor > sliceHeightInDm) {
                current = current->prev;
            }
            
            if(current == nullptr || (current->floor + current->size) < sliceHeightInDm) {
                
                pos = glm::vec3(x - centerOffsetX, 0, y - centerOffsetY);
                color = glm::vec3(0.1, 0.1, 0.15);  
                norm = glm::vec3(0, 1, 0);
                surfType = 0;
            }
            else {
                
                pos = glm::vec3(x - centerOffsetX, SLICE, y - centerOffsetY);
                color = getColorForType(current->type);
                norm = glm::vec3(0, 1, 0);  
                surfType = static_cast<int>(current->type);
            }
        }
        else {
            
            if(topSection == nullptr) {
                pos = glm::vec3(x - centerOffsetX, 0, y - centerOffsetY);
                norm = glm::vec3(0, 1, 0);
                color = glm::vec3(0.3, 0.5, 0.3);  
                surfType = 0;
            }
            else {
                pos = glm::vec3(x - centerOffsetX, scaledHeight, y - centerOffsetY);
                norm = normal(x, y);
                color = getColorForType(topSection->type);
                surfType = static_cast<int>(topSection->type);
            }
        }
        
        vertexpool.updateVertex(x, y, pos, norm, color, surfType);
    }
    
    
    template<typename VertexPoolType>
    void updateAllVertices(VertexPoolType& vertexpool, float SCALE, float SLICE, bool gpuUpdate = true) {
        for(int x = 0; x < dim.x; x++) {
            for(int y = 0; y < dim.y; y++) {
                updateVertex(x, y, vertexpool, SCALE, SLICE);
            }
        }
        if(gpuUpdate)
            vertexpool.updateGPU();  
    }
    
    
    template<typename VertexPoolType>
    void updateAllVertices(VertexPoolType& vertexpool, float SCALE, float SLICE, const bool layerVisible[8], bool gpuUpdate = true,
                          int vizMode = 0,  
                          const std::vector<float>* moistureMap = nullptr,
                          const std::vector<float>* temperatureMap = nullptr,
                          const std::vector<float>* effectiveMoistureMap = nullptr,
                          const std::vector<float>* effectiveTemperatureMap = nullptr,
                          const std::vector<float>* slopeMap = nullptr,
                          const std::vector<float>* aspectMap = nullptr,
                          const std::vector<float>* windDirectionMap = nullptr,
                          bool autoNormalizeMoisture = false,
                          bool autoNormalizeTemperature = false,
                          bool autoNormalizeMoistureEff = false,
                          bool autoNormalizeTemperatureEff = false,
                          bool autoNormalizeSlope = false) {
        
        
        float moistureMin = 0.0f, moistureMax = 1.0f;
        float temperatureMin = 0.0f, temperatureMax = 1.0f;
        float moistureEffMin = 0.0f, moistureEffMax = 1.0f;
        float temperatureEffMin = 0.0f, temperatureEffMax = 1.0f;
        float slopeMin = 0.0f, slopeMax = 1.0f;
        
        if (autoNormalizeMoisture && moistureMap && !moistureMap->empty()) {
            auto [min, max] = std::minmax_element(moistureMap->begin(), moistureMap->end());
            moistureMin = *min;
            moistureMax = *max;
        }
        if (autoNormalizeTemperature && temperatureMap && !temperatureMap->empty()) {
            auto [min, max] = std::minmax_element(temperatureMap->begin(), temperatureMap->end());
            temperatureMin = *min;
            temperatureMax = *max;
        }
        if (autoNormalizeMoistureEff && effectiveMoistureMap && !effectiveMoistureMap->empty()) {
            auto [min, max] = std::minmax_element(effectiveMoistureMap->begin(), effectiveMoistureMap->end());
            moistureEffMin = *min;
            moistureEffMax = *max;
        }
        if (autoNormalizeTemperatureEff && effectiveTemperatureMap && !effectiveTemperatureMap->empty()) {
            auto [min, max] = std::minmax_element(effectiveTemperatureMap->begin(), effectiveTemperatureMap->end());
            temperatureEffMin = *min;
            temperatureEffMax = *max;
        }
        if (autoNormalizeSlope && slopeMap && !slopeMap->empty()) {
            auto [min, max] = std::minmax_element(slopeMap->begin(), slopeMap->end());
            slopeMin = *min;
            slopeMax = *max;
        }
        
        for(int x = 0; x < dim.x; x++) {
            for(int y = 0; y < dim.y; y++) {
                updateVertexWithVisibility(x, y, vertexpool, SCALE, SLICE, layerVisible, vizMode,
                                          moistureMap, temperatureMap, effectiveMoistureMap,
                                          effectiveTemperatureMap, slopeMap, aspectMap, windDirectionMap,
                                          autoNormalizeMoisture, autoNormalizeTemperature,
                                          autoNormalizeMoistureEff, autoNormalizeTemperatureEff,
                                          autoNormalizeSlope,
                                          moistureMin, moistureMax,
                                          temperatureMin, temperatureMax,
                                          moistureEffMin, moistureEffMax,
                                          temperatureEffMin, temperatureEffMax,
                                          slopeMin, slopeMax);
            }
        }
        if(gpuUpdate)
            vertexpool.updateGPU();
    }
    
    
    template<typename VertexPoolType>
    void updateVertexWithVisibility(int x, int y, VertexPoolType& vertexpool, float SCALE, float SLICE, const bool layerVisible[8],
                                   int vizMode = 0,
                                   const std::vector<float>* moistureMap = nullptr,
                                   const std::vector<float>* temperatureMap = nullptr,
                                   const std::vector<float>* effectiveMoistureMap = nullptr,
                                   const std::vector<float>* effectiveTemperatureMap = nullptr,
                                   const std::vector<float>* slopeMap = nullptr,
                                   const std::vector<float>* aspectMap = nullptr,
                                   const std::vector<float>* windDirectionMap = nullptr,
                                   bool autoNormalizeMoisture = false,
                                   bool autoNormalizeTemperature = false,
                                   bool autoNormalizeMoistureEff = false,
                                   bool autoNormalizeTemperatureEff = false,
                                   bool autoNormalizeSlope = false,
                                   float moistureMin = 0.0f, float moistureMax = 1.0f,
                                   float temperatureMin = 0.0f, float temperatureMax = 1.0f,
                                   float moistureEffMin = 0.0f, float moistureEffMax = 1.0f,
                                   float temperatureEffMin = 0.0f, float temperatureEffMax = 1.0f,
                                   float slopeMin = 0.0f, float slopeMax = 1.0f) {
        if(x < 0 || x >= dim.x || y < 0 || y >= dim.y) return;
        
        Section* topSection = dat[x * dim.y + y];
        
        
        Section* visibleSection = topSection;
        while(visibleSection != nullptr && !layerVisible[static_cast<int>(visibleSection->type)]) {
            visibleSection = visibleSection->prev;  
        }
        
        
        float centerOffsetX = dim.x * 0.5f;
        float centerOffsetY = dim.y * 0.5f;
        
        
        if(visibleSection == nullptr) {
            glm::vec3 pos = glm::vec3(x - centerOffsetX, 0, y - centerOffsetY);
            glm::vec3 color = glm::vec3(0.1, 0.1, 0.15);  
            glm::vec3 norm = glm::vec3(0, 1, 0);
            int surfType = 0;
            vertexpool.updateVertex(x, y, pos, norm, color, surfType);
            return;
        }
        
        
        
        double visibleHeight = visibleSection->floor + visibleSection->size;
        double scaledVisibleHeight = visibleHeight * SCALE;
        
        glm::vec3 pos, color, norm;
        int surfType = static_cast<int>(visibleSection->type);
        
        
        bool sliceActive = (SLICE < 999999.0f);
        
        if(sliceActive && scaledVisibleHeight > SLICE) {
            
            double sliceHeightInDm = SLICE / SCALE;
            
            Section* current = visibleSection;
            while(current != nullptr && current->floor > sliceHeightInDm) {
                
                current = current->prev;
                while(current != nullptr && !layerVisible[static_cast<int>(current->type)]) {
                    current = current->prev;
                }
            }
            
            if(current == nullptr || (current->floor + current->size) < sliceHeightInDm) {
                pos = glm::vec3(x - centerOffsetX, 0, y - centerOffsetY);
                color = glm::vec3(0.1, 0.1, 0.15);
                norm = glm::vec3(0, 1, 0);
                surfType = 0;
            }
            else {
                pos = glm::vec3(x - centerOffsetX, SLICE, y - centerOffsetY);
                color = getColorForType(current->type);
                norm = glm::vec3(0, 1, 0);
                surfType = static_cast<int>(current->type);
            }
        }
        else {
            
            pos = glm::vec3(x - centerOffsetX, scaledVisibleHeight, y - centerOffsetY);
            
            
            
            norm = normalWithVisibility(x, y, layerVisible, SCALE);
            
            
            int idx = y * dim.x + x;
            
            
            auto normalizeValue = [](float value, bool autoNormalize, float minVal, float maxVal) -> float {
                if (!autoNormalize) return value;
                
                
                if (maxVal - minVal < 0.0001f) return 0.5f;
                
                
                return (value - minVal) / (maxVal - minVal);
            };
            
            switch (vizMode) {
                case 0: 
                    color = getColorForType(visibleSection->type);
                    break;
                    
                case 1: 
                    if (moistureMap && idx < static_cast<int>(moistureMap->size())) {
                        float moisture = (*moistureMap)[idx];
                        moisture = normalizeValue(moisture, autoNormalizeMoisture, moistureMin, moistureMax);
                        color = moistureToColor(moisture);
                    } else {
                        color = glm::vec3(0.5f); 
                    }
                    break;
                    
                case 2: 
                    if (temperatureMap && idx < static_cast<int>(temperatureMap->size())) {
                        float temp = (*temperatureMap)[idx];
                        temp = normalizeValue(temp, autoNormalizeTemperature, temperatureMin, temperatureMax);
                        color = temperatureToColor(temp);
                    } else {
                        color = glm::vec3(0.5f);
                    }
                    break;
                    
                case 3: 
                    if (effectiveMoistureMap && idx < static_cast<int>(effectiveMoistureMap->size())) {
                        float moisture = (*effectiveMoistureMap)[idx];
                        moisture = normalizeValue(moisture, autoNormalizeMoistureEff, moistureEffMin, moistureEffMax);
                        color = moistureToColor(moisture); 
                    } else {
                        color = glm::vec3(0.5f);
                    }
                    break;
                
                case 4: 
                    if (effectiveTemperatureMap && idx < static_cast<int>(effectiveTemperatureMap->size())) {
                        float temp = (*effectiveTemperatureMap)[idx];
                        temp = normalizeValue(temp, autoNormalizeTemperatureEff, temperatureEffMin, temperatureEffMax);
                        color = temperatureToColor(temp); 
                    } else {
                        color = glm::vec3(0.5f);
                    }
                    break;
                
                case 5: 
                    if (slopeMap && idx < static_cast<int>(slopeMap->size())) {
                        float slope = (*slopeMap)[idx];
                        
                        
                        if (autoNormalizeSlope) {
                            slope = normalizeValue(slope, true, slopeMin, slopeMax);
                            
                            slope *= 60.0f;
                        }
                        
                        
                        const float t1 = GeologikConfig::slopeViz.flatThreshold;
                        const float t2 = GeologikConfig::slopeViz.moderateThreshold;
                        const float t3 = GeologikConfig::slopeViz.steepThreshold;
                        
                        if (slope < t1) {
                            
                            float t = slope / t1;
                            color = glm::mix(glm::vec3(0.1f, 0.3f, 0.1f), glm::vec3(0.3f, 0.7f, 0.2f), t);
                        } else if (slope < t2) {
                            
                            float t = (slope - t1) / (t2 - t1);
                            color = glm::mix(glm::vec3(0.3f, 0.7f, 0.2f), glm::vec3(0.9f, 0.9f, 0.2f), t);
                        } else if (slope < t3) {
                            
                            float t = (slope - t2) / (t3 - t2);
                            color = glm::mix(glm::vec3(0.9f, 0.9f, 0.2f), glm::vec3(0.95f, 0.5f, 0.1f), t);
                        } else {
                            
                            float t = std::min((slope - t3) / 15.0f, 1.0f);
                            color = glm::mix(glm::vec3(0.95f, 0.5f, 0.1f), glm::vec3(0.9f, 0.1f, 0.1f), t);
                        }
                    } else {
                        color = glm::vec3(0.5f);
                    }
                    break;
                    
                case 6: 
                    if (aspectMap && idx < static_cast<int>(aspectMap->size())) {
                        
                        
                        float aspect = (*aspectMap)[idx];  
                        
                        
                        float hue = aspect / 360.0f;
                        
                        
                        
                        float r = 0.5f + 0.5f * std::cos(hue * 6.28318f);              
                        float g = 0.5f + 0.5f * std::cos((hue - 0.25f) * 6.28318f);    
                        float b = 0.5f + 0.5f * std::cos((hue - 0.5f) * 6.28318f);     
                        color = glm::vec3(r, g, b);
                    } else {
                        color = glm::vec3(0.5f);
                    }
                    break;
                    
                case 7: 
                    if (windDirectionMap && idx < static_cast<int>(windDirectionMap->size())) {
                        
                        
                        
                        float windDir = (*windDirectionMap)[idx];  
                        
                        
                        float hue = windDir;  
                        
                        
                        float r = 0.5f + 0.5f * std::cos(hue * 6.28318f);              
                        float g = 0.5f + 0.5f * std::cos((hue - 0.25f) * 6.28318f);    
                        float b = 0.5f + 0.5f * std::cos((hue - 0.5f) * 6.28318f);     
                        color = glm::vec3(r, g, b);
                    } else {
                        color = glm::vec3(0.5f);
                    }
                    break;
                    
                default:
                    color = getColorForType(visibleSection->type);
            }
        }
        
        vertexpool.updateVertex(x, y, pos, norm, color, surfType);
    }
    
    
    
    glm::vec3 normalWithVisibility(int x, int y, const bool layerVisible[8], float SCALE) const {
        
        auto getVisibleHeight = [&](int px, int py) -> double {
            if(px < 0 || px >= dim.x || py < 0 || py >= dim.y) return 0.0;
            
            Section* sec = dat[px * dim.y + py];
            
            
            while(sec != nullptr && !layerVisible[static_cast<int>(sec->type)]) {
                sec = sec->prev;
            }
            
            if(sec == nullptr) return 0.0;
            
            return (sec->floor + sec->size) * SCALE;
        };
        
        double hL = getVisibleHeight(x - 1, y);
        double hR = getVisibleHeight(x + 1, y);
        double hD = getVisibleHeight(x, y - 1);
        double hU = getVisibleHeight(x, y + 1);
        
        glm::vec3 norm = glm::normalize(glm::vec3(hL - hR, 2.0f, hD - hU));
        return norm;
    }
    
    
    
    
    bool saveToFile(const std::string& filename) const {
        std::ofstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "FEHLER: Konnte Datei '" << filename << "' nicht öffnen!\n";
            return false;
        }
        
        
        uint8_t version = 1;
        file.write(reinterpret_cast<const char*>(&version), sizeof(uint8_t));
        
        
        uint16_t width = static_cast<uint16_t>(dim.x);
        uint16_t height = static_cast<uint16_t>(dim.y);
        file.write(reinterpret_cast<const char*>(&width), sizeof(uint16_t));
        file.write(reinterpret_cast<const char*>(&height), sizeof(uint16_t));
        
        
        for (int x = 0; x < dim.x; x++) {
            for (int y = 0; y < dim.y; y++) {
                uint16_t layers[8] = {0};  
                
                
                layers[0] = static_cast<uint16_t>(get_height_of_type(x, y, SurfaceType::SNOW));
                layers[1] = static_cast<uint16_t>(get_height_of_type(x, y, SurfaceType::WATER));
                layers[2] = static_cast<uint16_t>(get_height_of_type(x, y, SurfaceType::GRASS));
                layers[3] = static_cast<uint16_t>(get_height_of_type(x, y, SurfaceType::SOIL));
                layers[4] = static_cast<uint16_t>(get_height_of_type(x, y, SurfaceType::SAND));
                layers[5] = static_cast<uint16_t>(get_height_of_type(x, y, SurfaceType::LIMESTONE));
                layers[6] = static_cast<uint16_t>(get_height_of_type(x, y, SurfaceType::STONE));
                layers[7] = static_cast<uint16_t>(get_height_of_type(x, y, SurfaceType::BEDROCK));
                
                
                file.write(reinterpret_cast<const char*>(layers), sizeof(uint16_t) * 8);
            }
        }
        
        file.close();
        return true;
    }
    
    
    bool loadFromFile(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "FEHLER: Konnte Datei '" << filename << "' nicht öffnen!\n";
            return false;
        }
        
        
        uint8_t version;
        file.read(reinterpret_cast<char*>(&version), sizeof(uint8_t));
        if (version != 1) {
            std::cerr << "FEHLER: Ungültige Datei-Version " << (int)version << " (erwartet: 1)\n";
            return false;
        }
        
        
        uint16_t width, height;
        file.read(reinterpret_cast<char*>(&width), sizeof(uint16_t));
        file.read(reinterpret_cast<char*>(&height), sizeof(uint16_t));
        
        
        if (width != dim.x || height != dim.y) {
            std::cerr << "FEHLER: Dimensionen stimmen nicht überein!\n";
            std::cerr << "  Datei: " << width << "x" << height << "\n";
            std::cerr << "  Aktuell: " << dim.x << "x" << dim.y << "\n";
            dim.x = width;
            dim.y = height;
            
        }
        
        
        for (int x = 0; x < dim.x; x++) {
            for (int y = 0; y < dim.y; y++) {
                
                clear(x, y);
                
                
                uint16_t layers[8] = {0};
                file.read(reinterpret_cast<char*>(layers), sizeof(uint16_t) * 8);
                
                
                
                const SurfaceType layerOrder[8] = {
                    SurfaceType::BEDROCK,    
                    SurfaceType::STONE,      
                    SurfaceType::LIMESTONE,  
                    SurfaceType::SAND,       
                    SurfaceType::SOIL,       
                    SurfaceType::GRASS,      
                    SurfaceType::WATER,      
                    SurfaceType::SNOW        
                };
                
                for (int i = 7; i >= 0; i--) {  
                    double size = static_cast<double>(layers[i]);
                    if (size > 0.0) {
                        Section* section = pool.get(size, layerOrder[7 - i]);
                        if (section != nullptr) {
                            add(x, y, section);
                        }
                    }
                }
            }
        }
        
        file.close();
        return true;
    }
};

