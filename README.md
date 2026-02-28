# Geo-Logik

Eine interaktive GPU-basierte hydraulische Erosionssimulation mit prozeduraler Terrain-Generierung und einem physikalisch motivierten Klimamodell.

---

## Inhaltsverzeichnis

1. [Überblick](#überblick)
2. [Features](#features)
3. [Abhängigkeiten](#abhängigkeiten)
4. [Build](#build)
5. [Steuerung](#steuerung)
6. [Architektur](#architektur)
7. [Terrain-Generierung](#terrain-generierung)
8. [Klimamodell](#klimamodell)
9. [Erosionssimulation (GPU)](#erosionssimulation-gpu)
10. [Shader-Pipeline](#shader-pipeline)
11. [Visualisierungsmodi](#visualisierungsmodi)
12. [Dateiformat](#dateiformat)

---

## Überblick

Geo-Logik simuliert die Entstehung und Veränderung von Geländeoberflächen durch hydraulische Erosion. Das Terrain wird prozedural aus mehreren überlagerten Gesteinsschichten aufgebaut; anschließend können Regen, Schnee, Schmelzwasser und Flusserosion die Landschaft in Echtzeit umformen – vollständig auf der GPU berechnet.

---

## Features

- **Prozedurale Generierung** aus 8 überlagerten Materialschichten (Grundgestein → Stein → Kalkstein → Sand → Boden → Gras / Schnee / Wasser)
- **Multi-Scale-Noise** für jede Schicht, unabhängig konfigurierbar (Einfluss-Gewicht, Skalengradient, Seed-Offset)
- **Physikalisches Klimamodell** mit orographischem Effekt, Lapse-Rate und Windexposition
- **GPU-Erosionssimulation** via OpenGL-Compute-Shader (Double-Buffering, D4/D8-Flow-Methode)
- **Schneedynamik**: Niederschlag, Lawinenfluss (slope-gewichtet), Schmelze
- **Echtzeitvisualisierung** des 3D-Meshes mit Lambert-Beleuchtung
- **8 Visualisierungsmodi**: Layer-Farben, Feuchte, Temperatur, Effektivklima, Gefälle, Exposition, Windrichtung
- **ImGui-UI** mit Tabs für Generator, Erosion, Kamera und Dateiverwaltung
- **Binäres Speicherformat** – Terrain-Zustand vollständig speichern und laden

---

## Abhängigkeiten

| Bibliothek | Verwendung |
|------------|-----------|
| SDL2 | Fenster, OpenGL-Kontext, Events |
| GLEW | OpenGL-Extension-Loader |
| OpenGL 4.6 | Render- und Compute-Shader |
| GLM | Matrizen / Vektoren |
| Dear ImGui | Benutzeroberfläche |

### Installation (Debian/Ubuntu)

```bash
sudo apt install libsdl2-dev libglew-dev libglm-dev
```

ImGui ist als Submodul unter `imgui/` eingebunden und wird direkt mitgebaut.

---

## Build

```bash
make          # Baut das Hauptprogramm → ./layermap_viz
make clean    # Löscht alle Build-Artefakte
```

Compiler: `g++`, Standard: C++17, Optimierung: `-O3`.

---

## Steuerung

### Kamera

| Eingabe | Aktion |
|---------|--------|
| Linke Maustaste + Ziehen | Kamera drehen (Orbit) |
| Mausrad | Zoom (Distanz zum Zentrum) |
| Pfeiltasten | Kamera lateral verschieben |

### Tastatur

| Taste | Aktion |
|-------|--------|
| `Leertaste` | Erosionssimulation starten / stoppen |
| `W` | Wireframe-Modus umschalten |
| `S` | Slice-Modus umschalten (horizontaler Querschnitt) |
| `P` | Einmaligen Regenfall auslösen |
| `M` | Einmaligen Schneeschmelze-Pass auslösen |
| `N` | Einmalige Wasserverdunstung auslösen |
| `Esc` | Programm beenden |

---

## Architektur

```
src/
├── main.cpp                      Einstiegspunkt
├── core/
│   ├── application.h             Haupt-Loop, Event-Handling, SDL/GL-Lifecycle
│   ├── application_state.h       POD-Structs für alle Laufzeitzustände
│   ├── config.h                  Compile-Zeit-Konstanten (Fenster, Kamera, Erosion, …)
│   ├── layer_map.h               CPU-Terrain-Datenstruktur (Section-Listen + Pool)
│   ├── multiscale_noise.h        Rekursiver Multi-Scale-Noise-Generator
│   ├── param_conversion.h        UI-Parameter → GeologikConfig
│   └── terrain_utils.h           Hilfsfunktionen (Höhenbereich, Skala, Kameradistanz)
├── terrain/
│   ├── geologik_config.h         Globale Layer-/Klima-Konfiguration (inline-Variablen)
│   ├── geologik_generator.h      Prozeduraler Terrain-Generator
│   └── erosion_system.h          GPU-Erosionssystem (Compute-Shader-Verwaltung)
├── rendering/
│   ├── camera.h                  Orbit-Kamera
│   ├── gpu_buffer.h              SSBO-Wrapper (create/update/read/bind)
│   ├── renderer.h                Draw-Call + Kamera-Uniforms
│   └── vertexpool.h              CPU/GPU-Vertex-Mesh-Verwaltung
└── ui/
    └── user_interface.h          ImGui-Tabs (via AppContext-Zeiger und -Callbacks)

shaders/
├── terrain.vert / terrain.frag   Render-Shader (Lambertian)
├── rain.comp                     Niederschlags-Pass
├── snow.comp                     Schnee-Redistribution und Schmelze
├── erosion.comp                  Wasserfluss und Materialerosion
├── environment.comp              Schneeschmelze und Verdunstung (Umwelt-Pass)
├── copy.comp                     Puffer-Kopie für Double-Buffering
└── shader_manager.h              Compile/Link/Dispatch-Utilities (static)
```

### Frame-Ablauf

```
handleEvents()
  └─ SDL-Events → Kamera, Tastatur, ImGui
update()
  ├─ [falls needsRegeneration] → initializeTerrain()
  ├─ [falls erosion läuft]
  │   ├─ addRain()          alle rainInterval Iterationen
  │   ├─ step(N)            N Erosionsiterationen auf der GPU
  │   │   ├─ [Schnee vorhanden] copy → snow.comp
  │   │   ├─ copy → erosion.comp
  │   │   └─ ping-pong Buffer tauschen
  │   ├─ syncLayerMapFromTiles()   alle topoInterval/meshInterval Schritte
  │   └─ updateTerrainMesh()
  └─ ui.render()            ImGui-Fenster zeichnen
renderFrame()
  └─ Terrain-Draw-Call + ImGui-Render + SDL_GL_SwapWindow
```

---

## Terrain-Generierung

Die Generierung läuft in `GeologikGenerator::generate()` in vier Phasen:

### 1. Noise-Maps

Für jeden der 8 Layer sowie für Feuchte, Temperatur und Windrichtung wird eine separate `MultiScaleNoise`-Karte erzeugt. Der Algorithmus beginnt mit einem 2×2-Grid und verdoppelt die Auflösung iterativ bis zur nächsten Zweierpotenz. Jeder neue Pixel ist eine gewichtete Summe aus bilinear interpoliertem Elternwert und neuem Zufallswert:

```
pixel = parentInfluence * interpolatedParent + (1 - parentInfluence) * randomValue
```

`initialInfluence` und `scaleGradient` sind pro Layer konfigurierbar.

### 2. Layer-Generierung

Layer werden in fester Reihenfolge von unten nach oben generiert (Grundgestein zuerst). Jeder Layer erhält eine Höhe proportional zu seinem Noise-Wert, skaliert auf `[minHeight, maxHeight]`. Optional filtert eine Region-Map (zweite Noise-Karte mit Schwellwert), ob der Layer auf einer Kachel überhaupt vorkommt.

**Schichtreihenfolge:**

| Index | Material | Generiert durch |
|-------|----------|-----------------|
| 0 | Schnee | Simulation |
| 1 | Wasser | Simulation |
| 2 | Gras | Biom-Regeln |
| 3 | Boden | Noise + Biom |
| 4 | Sand | Noise + Region |
| 5 | Kalkstein | Noise + Region |
| 6 | Stein | Noise |
| 7 | Grundgestein | Noise (Basisschicht) |

### 3. Biom-Zuweisung

Nach der Höhen-Generierung werden Gras, Boden und Sand abhängig von Temperatur, Feuchte, Gesamthöhe und Gefälle zugewiesen (`USE_BIOME_RULES = true`).

### 4. Topographische Ableitungen

Gefälle- und Aspekt-Karten werden per Finite-Differenzen berechnet. Diese fließen in das effektive Klimamodell ein.

---

## Klimamodell

Das Klimamodell erzeugt räumlich variable **effektive Feuchte** und **effektive Temperatur** aus den Roh-Noise-Karten. Diese Karten werden als SSBOs direkt an die Erosions-Compute-Shader übergeben.

### Temperatur-Lapse-Rate

Die Temperatur nimmt mit der Höhe ab:

```
effectiveTemp = baseTemp - lapseRate * (elevation / referenceElevation)
```

### Orographischer Effekt

Luft, die gegen einen Hang gedrückt wird (Windexposition), gibt Feuchte ab:

```
effectiveMoisture = baseMoisture * orographicFactor(slope, aspect, windDirection)
```

### Konfiguration (`GeologikConfig::ClimateModelParams`)

| Parameter | Bedeutung |
|-----------|-----------|
| `lapseRate` | Temperaturabnahme pro 1000 dm Höhe |
| `exposureStrength` | Stärke des Windexpositions-Effekts |
| `windDirection` | Vorherrschende Windrichtung in Grad (0 = N, 90 = O, 270 = W) |
| `orographicStrength` | Intensität des Regen-Schatten-Effekts |

---

## Erosionssimulation (GPU)

Die Simulation läuft vollständig auf der GPU in OpenGL-Compute-Shadern. Das `ErosionSystem` verwaltet drei SSBOs:

- **Buffer A / B** – Ping-Pong für Erosions-Iterationen
- **Buffer Mid** – Zwischenpuffer für den Schnee-Pass

### Iterations-Ablauf pro Schritt

```
1. [Schnee vorhanden] copy(A → Mid) → snow.comp(In=A, Out=Mid)
   [kein Schnee]      copy(A → Mid)
2. copy(Mid → B) → erosion.comp(In=Mid, Out=B)
3. swap(A ↔ B)
```

### Erosions-Parameter

| Parameter | Bedeutung |
|-----------|-----------|
| `erosionStrength` | Basisstärke des Materialabtrags |
| `waterFlowRate` | Anteil des Höhenunterschieds, der als Wasser weiterfließt |
| `depositionSlope` | Unter diesem Gefälle kein Abtrag (Ablagerungszone) |
| `waterErosionBoostThreshold` | Ab dieser Wassermenge (dm) greift der Wasser-Boost |
| `waterErosionMaxBoost` | Maximaler Multiplikator durch Wasser-Boost |
| `flowMethod` | `D4` = 4 Nachbarn, `D8` = 8 Nachbarn (realistischer) |
| `baseEvaporationRate` | Verdunstungsanteil des Wassers pro Iteration |
| `moistureErosionFactor` | Mindestfaktor in trockenen Regionen (Klima-Modulation) |

### Schnee-Parameter

| Parameter | Bedeutung |
|-----------|-----------|
| `snowCriticalSlope` | Mindestsefälle für Lawinenbewegung |
| `snowFlowMaxFraction` | Maximaler Schneeanteil der pro Schritt fließt |
| `maxSnowPerTile` | Maximale Schneedecke (dm); Überschuss → Schmelzwasser |
| `snowDensityRatio` | Wasser/Schnee-Dichte (1 dm Wasser → 1/ratio dm Schnee) |
| `snowMeltThreshold` | Normalisierte Temperatur ab der Schnee schmilzt |
| `snowMeltRate` | Schmelzanteil pro Grad über Threshold |

### Interner Speicher-Trick (GPUTile)

Jede Kachel ist als 4 × `uint32` gespeichert. Jeder `uint32` kodiert zwei Layer à 16 Bit:

```
heights[0]: bits[15:0]  = Schnee,     bits[31:16] = Wasser
heights[1]: bits[15:0]  = Gras,       bits[31:16] = Boden
heights[2]: bits[15:0]  = Sand,       bits[31:16] = Kalkstein
heights[3]: bits[15:0]  = Stein,      bits[31:16] = Grundgestein
```

Subtraktionen werden atomar über den 16-Bit-Overflow-Trick realisiert:
```glsl
atomicAdd(buffer, (0x10000 - amount) & 0xFFFF);  // entspricht -amount im unsigned-Raum
```

---

## Shader-Pipeline

### Render-Shader

| Shader | Aufgabe |
|--------|---------|
| `terrain.vert` | MVP-Transformation, Weitergabe von Farbe und Normale |
| `terrain.frag` | Lambertian-Beleuchtung (statische Sonne, Ambient 0.4) |

### Compute-Shader

| Shader | Workgroup | Aufgabe |
|--------|-----------|---------|
| `rain.comp` | 16×16 | Niederschlag (Regen oder Schneefall per Temperaturvergleich) |
| `snow.comp` | 16×16 | Lawinenfluss + Schmelze |
| `erosion.comp` | 16×16 | Wasserfluss + Materialerosion (D4/D8) |
| `environment.comp` | 64×1 (zeilenweise) | Schneeschmelze + Wasser-Verdunstung |
| `copy.comp` | 64×1 | Puffer-Kopie für Double-Buffering |

---

## Visualisierungsmodi

Umschaltbar über den **Visualization**-Tab in der UI:

| Modus | Darstellung |
|-------|-------------|
| **Layers** | Biom-Farben nach oberster Materialschicht |
| **Moisture** | Roh-Feuchte-Karte (Noise-basiert) |
| **Temperature** | Roh-Temperatur-Karte |
| **Moisture (eff.)** | Effektive Feuchte nach orographischer Korrektur |
| **Temperature (eff.)** | Effektive Temperatur nach Lapse-Rate |
| **Slope** | Geländegefälle in Grad |
| **Aspect** | Hangausrichtung (Himmelsrichtung der Hangneigung) |
| **Wind Direction** | Lokale Windrichtungs-Noise-Karte |

---

## Dateiformat

Alle Daten werden binär in eine `.dat`-Datei geschrieben (kein Text, kein Header-Padding). Das Format ist versioniert; Version 1 ist der aktuelle Stand.

```
// Specification for the shared file format:
// all data is written to the file raw -> this is a binary data format.

uint8_t version = 1; // for now this is 1, but may be incremented in the furure if we ever decide to change anything about the file format.
uint16_t width;
uint16_t height;

tile data[width * height];

// the data contain the following information for each 'tile':

struct tile
{
  uint16_t layers[8] { // all the heights are in decimeters (sry).
    snowHeight, 
    waterHeight, 
    grassHeight, 
    soilHeight, 
    sandHeight, 
    limeStoneHeight, 
    stoneHeight, 
    bedrockHeight // cannot be carried away by erosion 
  };
  
  // within the 'world' the terrain types can only ever be layered in the exact same order as in the array. So snow is always on top, then follows water, ..., with bedrock as the last layer.
}
```

Gespeichert wird ausschließlich der LayerMap-Zustand (Schichthöhen). Noise-Maps, Klimakarten und topographische Ableitungen werden nach dem Laden automatisch neu berechnet.