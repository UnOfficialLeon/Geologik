# Compiler
CXX = g++

# Flags
CXXFLAGS = -std=c++17 -O3 -Wall -Wextra -Isrc/core -Isrc/terrain -Isrc/rendering -Isrc/ui -Iimgui -Iimgui/backends -I/usr/include/SDL2

# Libraries
LDFLAGS = -lSDL2 -lGLEW -lGL

# ImGui sources
IMGUI_SOURCES = imgui/imgui.cpp imgui/imgui_draw.cpp imgui/imgui_tables.cpp imgui/imgui_widgets.cpp \
                imgui/backends/imgui_impl_sdl2.cpp imgui/backends/imgui_impl_opengl3.cpp

# Shader sources (for dependency tracking)
SHADER_SOURCES = $(wildcard shaders/*.vert) $(wildcard shaders/*.frag) $(wildcard shaders/*.comp)

# Main target
all: layermap_viz

layermap_viz: src/main.cpp src/core/layer_map.h src/terrain/geologik_generator.h src/terrain/erosion_system.h src/rendering/vertexpool.h src/rendering/camera.h $(IMGUI_SOURCES) $(SHADER_SOURCES)
	$(CXX) $(CXXFLAGS) src/main.cpp $(IMGUI_SOURCES) $(LDFLAGS) -o layermap_viz

# Legacy targets (optional)
legacy-all: erosion_viz terrain_gen layermap_gen

erosion_viz: legacy/main.cpp legacy/application.cpp legacy/mesh_manager.cpp $(IMGUI_SOURCES)
	$(CXX) $(CXXFLAGS) legacy/main.cpp legacy/application.cpp legacy/mesh_manager.cpp $(IMGUI_SOURCES) $(LDFLAGS) -o erosion_viz

terrain_gen: legacy/terrain_gen.cpp legacy/terrain_gen.h src/core/noise.h
	$(CXX) $(CXXFLAGS) legacy/terrain_gen.cpp -o terrain_gen

layermap_gen: legacy/layermap_gen.cpp legacy/layermap_terrain_gen.h src/core/layer_map.h src/core/noise.h $(TERRAIN_SOURCES)
	$(CXX) $(CXXFLAGS) legacy/layermap_gen.cpp $(TERRAIN_SOURCES) -o layermap_gen

clean:
	rm -f layermap_viz erosion_viz terrain_gen layermap_gen imgui.ini

.PHONY: all legacy-all clean