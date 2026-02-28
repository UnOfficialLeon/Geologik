// Einfaches Lambertian-Beleuchtungsmodell für das Terrain-Mesh.
// Das Vertex-Farbattribut enthält bereits die biom-abhängige Farbe;
// hier wird nur Licht und Ambiente aufgeschlagen.
#version 330 core

in vec3 FragColor;   // Biom-Farbe vom Vertex-Shader
in vec3 FragNormal;  // Interpolierte Oberflächennormale
in vec3 FragPos;     // Weltposition (für zukünftige Lichtberechnung)

out vec4 FinalColor;

void main() {
    vec3 lightDir = normalize(vec3(0.5, 1.0, 0.3));  // Statische Sonne, leicht schräg von links-oben
    vec3 normal = normalize(FragNormal);
    
    float diff    = max(dot(normal, lightDir), 0.0);  // Diffuser Lambert-Term
    float ambient = 0.4;                               // Verhindert vollschöne Schattenbereiche
    
    vec3 result = FragColor * (ambient + diff * 0.6);
    FinalColor = vec4(result, 1.0);
}