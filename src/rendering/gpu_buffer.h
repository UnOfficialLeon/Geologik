// Wrapper um einen OpenGL Shader Storage Buffer Object (SSBO).
// Kapselt Erstellen, Hochladen, Lesen und Binden von Puffern für Compute-Shader.
#pragma once

#include <GL/glew.h>
#include <cstdint>
#include <cstring>      
#include <iostream>

class GPUBuffer {
private:
    GLuint bufferID = 0;
    size_t elementCount = 0;
    size_t elementSize = 0;
    
public:
    GPUBuffer() {}
    
    ~GPUBuffer() {
        destroy();
    }
    
    // Erstellt den SSBO und initialisiert ihn mit den übergebenen Daten.
    // Ein vorhandener Puffer wird vorher zerstört.
    template<typename T>
    void create(const T* data, size_t count) {
        if (bufferID != 0) {
            destroy();
        }
        
        elementCount = count;
        elementSize = sizeof(T);
        
        glGenBuffers(1, &bufferID);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, bufferID);
        glBufferData(GL_SHADER_STORAGE_BUFFER, count * sizeof(T), data, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
        
        std::cout << "GPU Buffer erstellt: " << count << " Elemente à " << sizeof(T) << " bytes\n";
    }
    
    // Aktualisiert den Puffer mit neuen Daten (glBufferSubData – keine Neuallokation).
    template<typename T>
    void update(const T* data, size_t count) {
        if (bufferID == 0) {
            std::cerr << "Fehler: Buffer nicht initialisiert!\n";
            return;
        }
        
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, bufferID);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, count * sizeof(T), data);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    }
    
    // Liest den Puffer von der GPU zurück in den CPU-Speicher (blockiert bis zur Fertigstellung).
    template<typename T>
    void read(T* data, size_t count) {
        if (bufferID == 0) {
            std::cerr << "Fehler: Buffer nicht initialisiert!\n";
            return;
        }
        
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, bufferID);
        void* ptr = glMapBuffer(GL_SHADER_STORAGE_BUFFER, GL_READ_ONLY);
        if (ptr) {
            memcpy(data, ptr, count * sizeof(T));
            glUnmapBuffer(GL_SHADER_STORAGE_BUFFER);
        }
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    }
    
    // Bindet den SSBO an den angegebenen Binding-Point für Compute-Shader.
    void bind(GLuint bindingPoint = 0) {
        if (bufferID == 0) {
            std::cerr << "Fehler: Buffer nicht initialisiert!\n";
            return;
        }
        
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, bindingPoint, bufferID);
    }
    
    
    void unbind() {
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    }
    
    
    void destroy() {
        if (bufferID != 0) {
            glDeleteBuffers(1, &bufferID);
            bufferID = 0;
            elementCount = 0;
            elementSize = 0;
        }
    }
    
    
    GLuint getID() const { return bufferID; }
    size_t getCount() const { return elementCount; }
    size_t getSize() const { return elementSize; }
};

