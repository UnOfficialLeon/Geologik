// Utility-Klasse für das Laden, Kompilieren, Linken und Dispatchen
// von OpenGL-Shadern (Vertex-, Fragment- und Compute-Shader).
// Alle Methoden sind static – keine Instanz erforderlich.
#ifndef SHADER_MANAGER_H
#define SHADER_MANAGER_H

#include <GL/glew.h>
#include <iostream>
#include <string>
#include <fstream>
#include <sstream>

class ShaderManager {
public:
    // Kompiliert einen einzelnen Shader (Vertex, Fragment oder Compute).
    // Gibt 0 zurück und gibt eine Fehlermeldung aus, wenn die Kompilierung scheitert.
    static GLuint compileShader(const std::string& source, GLenum type) {
        const char* src = source.c_str();
        GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);
        
        GLint success;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success) {
            char infoLog[512];
            glGetShaderInfoLog(shader, 512, nullptr, infoLog);
            std::cerr << "Shader-Kompilierungsfehler:\n" << infoLog << "\n";
            return 0;
        }
        
        return shader;
    }
    
    // Erstellt ein Render-Shader-Programm aus Vertex- und Fragment-Quellcode.
    static GLuint createShaderProgram(const std::string& vertexSource, 
                                     const std::string& fragmentSource) {
        GLuint vertexShader = compileShader(vertexSource, GL_VERTEX_SHADER);
        GLuint fragmentShader = compileShader(fragmentSource, GL_FRAGMENT_SHADER);
        
        if (!vertexShader || !fragmentShader) {
            return 0;
        }
        
        return linkProgram(vertexShader, fragmentShader);
    }
    
    // Liest eine Shader-Datei von der Disk. Gibt einen Leerstring zurück, wenn die Datei nicht geöffnet werden konnte.
    static std::string loadShaderFile(const std::string& filePath) {
        std::ifstream file(filePath);
        if (!file.is_open()) {
            std::cerr << "Fehler: Shader-Datei nicht gefunden: " << filePath << "\n";
            return "";
        }
        
        std::stringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }
    
    // Erstellt ein Render-Shader-Programm direkt aus Dateipfaden.
    static GLuint createShaderProgramFromFiles(const std::string& vertexPath,
                                              const std::string& fragmentPath) {
        std::string vertexSource = loadShaderFile(vertexPath);
        std::string fragmentSource = loadShaderFile(fragmentPath);
        
        if (vertexSource.empty() || fragmentSource.empty()) {
            return 0;
        }
        
        return createShaderProgram(vertexSource, fragmentSource);
    }
    
    // Erstellt ein Compute-Shader-Programm aus GLSL-Quellcode.
    static GLuint createComputeShader(const std::string& computeSource) {
        GLuint computeShader = compileShader(computeSource, GL_COMPUTE_SHADER);
        
        if (!computeShader) {
            return 0;
        }
        
        GLuint program = glCreateProgram();
        glAttachShader(program, computeShader);
        glLinkProgram(program);
        
        GLint success;
        glGetProgramiv(program, GL_LINK_STATUS, &success);
        if (!success) {
            char infoLog[512];
            glGetProgramInfoLog(program, 512, nullptr, infoLog);
            std::cerr << "Compute Shader-Linking-Fehler:\n" << infoLog << "\n";
            glDeleteProgram(program);
            glDeleteShader(computeShader);
            return 0;
        }
        
        glDeleteShader(computeShader);
        return program;
    }
    
    // Lädt eine Compute-Shader-Datei und erstellt das Programm.
    static GLuint createComputeShaderFromFile(const std::string& computePath) {
        std::string computeSource = loadShaderFile(computePath);
        
        if (computeSource.empty()) {
            return 0;
        }
        
        return createComputeShader(computeSource);
    }
    
    // Bindet das Programm, dispatcht die Compute-Workgroups und setzt eine
    // SHADER_STORAGE_BARRIER, damit nachfolgende Lese-Zugriffe konsistente Daten sehen.
    static void dispatchCompute(GLuint program, GLuint workgroupsX, GLuint workgroupsY = 1, GLuint workgroupsZ = 1) {
        glUseProgram(program);
        glDispatchCompute(workgroupsX, workgroupsY, workgroupsZ);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    }
    
    // Gibt ein Shader-Programm frei. Kein-op wenn program == 0.
    static void deleteProgram(GLuint program) {
        if (program) {
            glDeleteProgram(program);
        }
    }
    
private:
    // Linkt Vertex- und Fragment-Shader zu einem fertigen Programm.
    // Gibt beide Shader-Objekte nach dem Linken frei.
    static GLuint linkProgram(GLuint vertexShader, GLuint fragmentShader) {
        GLuint program = glCreateProgram();
        glAttachShader(program, vertexShader);
        glAttachShader(program, fragmentShader);
        glLinkProgram(program);
        
        GLint success;
        glGetProgramiv(program, GL_LINK_STATUS, &success);
        if (!success) {
            char infoLog[512];
            glGetProgramInfoLog(program, 512, nullptr, infoLog);
            std::cerr << "Shader-Linking-Fehler:\n" << infoLog << "\n";
            glDeleteProgram(program);
            return 0;
        }
        
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
        
        return program;
    }
};

#endif 
