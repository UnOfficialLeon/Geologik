// Zeichnet das Terrain-Mesh auf den Bildschirm.
// Verwaltet das Shader-Programm (Vertex + Fragment) und setzt
// die Kamera-Uniforms vor jedem Draw-Call.
#pragma once

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>

#include "vertexpool.h"
#include "../core/application_state.h"
#include "../shaders/shader_manager.h"

class Renderer {
public:
    GLuint shaderProgram = 0;

    

    bool initialize() {
        shaderProgram = ShaderManager::createShaderProgramFromFiles(
            "shaders/terrain.vert", "shaders/terrain.frag");
        if (!shaderProgram) {
            std::cerr << "✗ Terrain-Shader konnte nicht geladen werden!\n";
            return false;
        }
        return true;
    }

    
    void cleanup() {
        if (shaderProgram) {
            glDeleteProgram(shaderProgram);
            shaderProgram = 0;
        }
    }

    

    void render(VertexPool& vertexPool,
                const AppState::CameraState& cam,
                const AppState::VisualizationState& vis,
                float minHeight,
                float maxHeight) const {
        glUseProgram(shaderProgram);

        // Kameraposition aus sphärischen Koordinaten (Elevation + Azimuth) in kartesische umrechnen.
        glm::vec3 cameraPos;
        cameraPos.x = cam.distance * std::sin(glm::radians(cam.angleY)) * std::cos(glm::radians(cam.angleX));
        cameraPos.y = cam.distance * std::sin(glm::radians(cam.angleX));
        cameraPos.z = cam.distance * std::cos(glm::radians(cam.angleY)) * std::cos(glm::radians(cam.angleX));

        // Orbitkamera: Blick immer auf das Terrain-Zentrum, verschoben um den Nutzer-Offset.
        float centerY = (minHeight + maxHeight) * 0.5f * vis.currentScale;
        glm::vec3 center(cam.offsetX, centerY, cam.offsetZ);

        glm::mat4 model      = glm::mat4(1.0f);
        glm::mat4 view       = glm::lookAt(cameraPos + center, center, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 projection = glm::perspective(glm::radians(45.0f), 1280.0f / 720.0f, 0.1f, 10000.0f);

        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"),      1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "view"),       1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));

        vertexPool.render();
    }
};
