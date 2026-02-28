// Generiert eine kontinuierliche Multi-Skalen-Float-Karte [0..1] über eine
// sukzessive Auflösungsverdopplung (aähnlich fraktales Brownsches Rauschen).
//
// Der Algorithmus beginnt mit einem 2×2-Grid und verdoppelt die Auflösung
// iterativ bis zur nächsten Zweierpotenz. Bei jedem Schritt wird jeder neue
// Pixel als gewichtete Summe von bilinear interpoliertem Elternwert und
// neuem Zufallswert berechnet. initialInfluence steuert das Startgewicht des
// Elternwerts; scaleGradient steuert, wie schnell der Einfluss mit jedem
// Level zunimmt.
#pragma once

#include <vector>
#include <cstdint>
#include <cmath>
#include <random>
#include <algorithm>
#include <iostream>

class MultiScaleNoise {
private:
    uint32_t seed;
    std::mt19937 rng;
    
    
    uint32_t nextPowerOf2(uint32_t n) const {
        if (n == 0) return 1;
        n--;
        n |= n >> 1;
        n |= n >> 2;
        n |= n >> 4;
        n |= n >> 8;
        n |= n >> 16;
        return n + 1;
    }
    
    
    bool isPowerOf2(uint32_t n) const {
        return n > 0 && (n & (n - 1)) == 0;
    }
    
    
    uint16_t randomValue() {
        return static_cast<uint16_t>(rng() & 0xFFFF);
    }
    
    
    float bilinearInterpolate(float q11, float q12, float q21, float q22, 
                              float tx, float ty) const {
        float r1 = q11 * (1.0f - tx) + q21 * tx;
        float r2 = q12 * (1.0f - tx) + q22 * tx;
        return r1 * (1.0f - ty) + r2 * ty;
    }
    
    // Expandiert pBuffer von filledWidth×filledWidth auf (filledWidth*2)×(filledWidth*2).
    // scaleFactor = aktuelles Gewicht des Elternwerts; wird rekursiv angepasst.
    void generateRecursive(uint16_t* pBuffer, 
                          uint32_t filledWidth, 
                          uint32_t maxWidth,
                          float scaleGradient,
                          float scaleFactor) {
        const uint32_t filledCount = filledWidth * filledWidth;
        const uint32_t targetWidth = filledWidth * 2;
        const uint32_t targetCount = targetWidth * targetWidth;
        const uint32_t maxCount = maxWidth * maxWidth;
        
        
        if (targetCount > maxCount) {
            std::cerr << "ERROR: targetCount > maxCount in generateRecursive\n";
            return;
        }
        
        // Speicherlayout: Jede Auflösungsebene liegt am Ende des Puffers; die höchste
        // Auflösung belegt die letzten maxWidth*maxWidth Elemente.
        const uint32_t offset       = maxCount - targetCount;
        const uint32_t filledOffset = maxCount - filledCount;
        const uint16_t* pReadBuffer  = pBuffer + filledOffset;
        uint16_t*       pWriteBuffer = pBuffer + offset;
        
        const float parentInfluence = scaleFactor;          // Gewicht des interpolierten Elternwerts
        const float noiseInfluence  = 1.0f - scaleFactor;  // Anteil neues Zufallsrauschen
        
        
        for (uint32_t y = 0; y < targetWidth; y++) {
            for (uint32_t x = 0; x < targetWidth; x++) {
                const uint32_t idx = y * targetWidth + x;
                
                
                const uint32_t px = x / 2;
                const uint32_t py = y / 2;
                const uint32_t parentIdx = py * filledWidth + px;
                
                
                
                
                
                const uint32_t pxR = (px + 1 < filledWidth) ? px + 1 : px;  
                const uint32_t pxL = (px > 0)               ? px - 1 : px;  
                const uint32_t pyD = (py + 1 < filledWidth) ? py + 1 : py;  
                const uint32_t pyU = (py > 0)               ? py - 1 : py;  
                
                
                const uint32_t pxNeighbor = (x & 1) ? pxR : pxL;
                const uint32_t pyNeighbor = (y & 1) ? pyD : pyU;
                
                
                const uint32_t hNeighborIdx = py          * filledWidth + pxNeighbor;
                const uint32_t vNeighborIdx = pyNeighbor  * filledWidth + px;
                const uint32_t dNeighborIdx = pyNeighbor  * filledWidth + pxNeighbor;
                
                
                
                const double top    = 0.75 * pReadBuffer[parentIdx]    + 0.25 * pReadBuffer[hNeighborIdx];
                const double bottom = 0.75 * pReadBuffer[vNeighborIdx] + 0.25 * pReadBuffer[dNeighborIdx];
                uint64_t parentValue = (uint64_t)std::round(0.75 * top + 0.25 * bottom);
                
                
                const uint64_t noiseValue = randomValue();
                const uint64_t finalValue = (uint64_t)std::round(
                    parentInfluence * parentValue + noiseInfluence * noiseValue
                );
                
                pWriteBuffer[idx] = static_cast<uint16_t>(std::min(finalValue, static_cast<uint64_t>(65535)));
            }
        }
        
        
        if (targetWidth >= maxWidth) {
            return;
        }
        
        
        std::cout << "  Multi-Scale Noise: " << targetWidth << "×" << targetWidth 
                  << " (" << (int)(parentInfluence*100) << "% parent, "
                  << (int)(noiseInfluence*100) << "% noise)\n";
        
        
        float nextScaleFactor = scaleFactor + (1.0f - scaleFactor) * scaleGradient;
        generateRecursive(pBuffer, targetWidth, maxWidth, scaleGradient, nextScaleFactor);
    }
    
public:
    MultiScaleNoise(uint32_t seed = 12345) : seed(seed), rng(seed) {}
    
    void setSeed(uint32_t newSeed) {
        seed = newSeed;
        rng.seed(seed);
    }
    
    

    std::vector<float> generate(uint32_t width, uint32_t height,
                                float initialInfluence = 0.5f,
                                float scaleGradient = 0.5f) {
        
        std::cout << "Generiere Multi-Scale Noise für " << width << "×" << height << "...\n";
        
        
        uint32_t maxDim = std::max(width, height);
        uint32_t powerOf2 = nextPowerOf2(maxDim);
        
        std::cout << "  Arbeits-Größe: " << powerOf2 << "×" << powerOf2 
                  << " (nächste Potenz von 2)\n";
        
        
        std::vector<uint16_t> buffer(powerOf2 * powerOf2);
        
        
        uint32_t offset = powerOf2 * powerOf2 - 4;
        buffer[offset + 0] = randomValue();
        buffer[offset + 1] = randomValue();
        buffer[offset + 2] = randomValue();
        buffer[offset + 3] = randomValue();
        
        std::cout << "  Start: 2×2 Grid initialisiert\n";
        
        
        generateRecursive(buffer.data(), 2, powerOf2, scaleGradient, initialInfluence);
        
        std::cout << "  Expansion abgeschlossen\n";
        
        
        std::vector<float> result(width * height);
        
        if (width == powerOf2 && height == powerOf2) {
            
            for (uint32_t i = 0; i < width * height; i++) {
                result[i] = buffer[i] / 65535.0f;
            }
            std::cout << "  Keine Resampling nötig\n";
        } else {
            
            std::cout << "  Resampling " << powerOf2 << "×" << powerOf2 
                      << " → " << width << "×" << height << "...\n";
            
            for (uint32_t y = 0; y < height; y++) {
                for (uint32_t x = 0; x < width; x++) {
                    
                    float sx = (x / (float)width) * powerOf2;
                    float sy = (y / (float)height) * powerOf2;
                    
                    uint32_t x0 = std::min((uint32_t)sx, powerOf2 - 1);
                    uint32_t y0 = std::min((uint32_t)sy, powerOf2 - 1);
                    uint32_t x1 = std::min(x0 + 1, powerOf2 - 1);
                    uint32_t y1 = std::min(y0 + 1, powerOf2 - 1);
                    
                    float tx = sx - x0;
                    float ty = sy - y0;
                    
                    float q11 = buffer[y0 * powerOf2 + x0] / 65535.0f;
                    float q12 = buffer[y1 * powerOf2 + x0] / 65535.0f;
                    float q21 = buffer[y0 * powerOf2 + x1] / 65535.0f;
                    float q22 = buffer[y1 * powerOf2 + x1] / 65535.0f;
                    
                    result[y * width + x] = bilinearInterpolate(q11, q12, q21, q22, tx, ty);
                }
            }
        }
        
        std::cout << "✓ Multi-Scale Noise generiert\n";
        return result;
    }
};

