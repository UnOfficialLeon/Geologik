// Transformiert Terrain-Vertices in Clip-Space und leitet
// Farbe und Normale an den Fragment-Shader weiter.
// Die Welt-Matrix ist immer die Identität; alle Skalierung
// (visState.currentScale) ist bereits in den Vertex-Positionen eingebakken.
#version 330 core

layout (location = 0) in vec3 aPos;      // Welt-Position in skalierden dm
layout (location = 1) in vec3 aColor;    // Biom-/Layer-Farbe (CPU-seitig berechnet)
layout (location = 2) in vec3 aNormal;   // Flächennormale (Finite-Differenzen)

out vec3 FragColor;
out vec3 FragNormal;
out vec3 FragPos;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main() {
    FragColor  = aColor;
    FragNormal = aNormal;
    FragPos    = vec3(model * vec4(aPos, 1.0));  // Welt-Position für Beleuchtung
    
    gl_Position = projection * view * model * vec4(aPos, 1.0);
}