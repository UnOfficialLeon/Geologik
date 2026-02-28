// Hält das CPU-seitige Terrain-Mesh (Vertices + Indices) und synchronisiert
// es bei Bedarf zur GPU. Vertices sind als Spalte-Zeile-Gitter organisiert;
// Dreiecke werden über ein gemeinsames Indexarray gebildet.
#pragma once

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <vector>
#include <iostream>

struct Vertex {
    glm::vec3 position;
    glm::vec3 color;      // Biom-/Visualisierungsfarbe, CPU-seitig berechnet
    glm::vec3 normal;
    int surfaceType;      // Index des SurfaceType-Enums (für zukünftige Shader-Nutzung)
    
    Vertex() : position(0.0f), color(0.5f), normal(0.0f, 1.0f, 0.0f), surfaceType(0) {}
};

class VertexPool {
private:
    std::vector<Vertex> vertices;
    GLuint vao, vbo, ebo;
    bool gpuInitialized;
    int gridWidth, gridHeight;
    
public:
    std::vector<unsigned int> indices;
    
    VertexPool() : vao(0), vbo(0), ebo(0), gpuInitialized(false), gridWidth(0), gridHeight(0) {}
    
    ~VertexPool() {
        cleanup();
    }
    
    
    void init(int width, int height) {
        gridWidth = width;
        gridHeight = height;
        
        
        vertices.clear();
        vertices.resize(width * height);
        
        
        for(int i = 0; i < width; i++) {
            for(int j = 0; j < height; j++) {
                int idx = i * height + j;
                vertices[idx].position = glm::vec3(i, 0, j);
                vertices[idx].color = glm::vec3(0.5f);
                vertices[idx].normal = glm::vec3(0, 1, 0);
                vertices[idx].surfaceType = 0;
            }
        }
        
        
        indices.clear();
        for(int i = 0; i < width - 1; i++) {
            for(int j = 0; j < height - 1; j++) {
                int topLeft = i * height + j;
                int topRight = topLeft + 1;
                int bottomLeft = (i + 1) * height + j;
                int bottomRight = bottomLeft + 1;
                
                
                indices.push_back(topLeft);
                indices.push_back(topRight);
                indices.push_back(bottomLeft);
                
                
                indices.push_back(bottomLeft);
                indices.push_back(topRight);
                indices.push_back(bottomRight);
            }
        }
        
        std::cout << "✓ VertexPool initialisiert: " << vertices.size() << " Vertices, " 
                  << indices.size() << " Indices\n";
    }
    
    
    void updateVertex(int x, int y, const glm::vec3& pos, const glm::vec3& normal, 
                     const glm::vec3& color, int surfType = 0) {
        if(x < 0 || x >= gridWidth || y < 0 || y >= gridHeight) return;
        
        int idx = x * gridHeight + y;
        vertices[idx].position = pos;
        vertices[idx].normal = normal;
        vertices[idx].color = color;
        vertices[idx].surfaceType = surfType;
    }
    
    
    const Vertex& getVertex(int x, int y) const {
        int idx = x * gridHeight + y;
        return vertices[idx];
    }
    
    
    void uploadToGPU() {
        if(!gpuInitialized) {
            glGenVertexArrays(1, &vao);
            glGenBuffers(1, &vbo);
            glGenBuffers(1, &ebo);
            gpuInitialized = true;
        }
        
        glBindVertexArray(vao);
        
        
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), 
                     vertices.data(), GL_DYNAMIC_DRAW);  
        
        
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), 
                     indices.data(), GL_STATIC_DRAW);
        
        
        
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));
        glEnableVertexAttribArray(0);
        
        
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, color));
        glEnableVertexAttribArray(1);
        
        
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
        glEnableVertexAttribArray(2);
        
        glBindVertexArray(0);
        
        std::cout << "✓ VertexPool auf GPU hochgeladen\n";
    }
    
    
    void updateGPU() {
        if(!gpuInitialized) {
            uploadToGPU();
            return;
        }
        
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(Vertex), vertices.data());
    }
    
    
    void render() {
        if(!gpuInitialized) return;
        
        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }
    
    GLuint getVAO() const { return vao; }
    int getVertexCount() const { return vertices.size(); }
    int getIndexCount() const { return indices.size(); }
    
    void cleanup() {
        if(gpuInitialized) {
            glDeleteVertexArrays(1, &vao);
            glDeleteBuffers(1, &vbo);
            glDeleteBuffers(1, &ebo);
            gpuInitialized = false;
        }
    }
    
private:
};

