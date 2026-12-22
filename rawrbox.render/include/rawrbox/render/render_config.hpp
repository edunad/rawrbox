#pragma once

// ---------------------------------
// DEFINES RELATED TO RAWRBOX.RENDER
// ---------------------------------

// RENDERER ------
// NOTE: IF THIS VALUE IS TOO HIGH, YOU MIGHT NEED TO INCREASE THE HEAP MEMORY
#define RB_RENDER_MAX_TEXTURES 8192
// NOTE: IF THIS VALUE IS TOO HIGH, YOU MIGHT NEED TO INCREASE THE HEAP MEMORY
#define RB_RENDER_MAX_VERTEX_TEXTURES  128
#define RB_RENDER_GPU_PICK_SAMPLE_SIZE 2
// ------

// MODELS ------
#define RB_RENDER_MAX_VERTICES       16000
#define RB_RENDER_MAX_INDICES        RB_RENDER_MAX_VERTICES * 3
#define RB_RENDER_MAX_DEBUG_VERTICES 65536

#define RB_MAX_BONES_PER_VERTEX            4
#define RB_RENDER_MAX_BONES_PER_MODEL      150
#define RB_RENDER_BUFFER_INCREASE_OFFSET   256 // To prevent the vertex / index buffer from resizing too often, increase this value
#define RB_RENDER_MAX_INSTANCE_BUFFER_SIZE (64ULL << 20U)
#define RB_RENDER_GPU_CULL_MIN_INSTANCES   64U
#define RB_RENDER_MAX_SHADOW_INDICES       (4ULL << 20U)
// -------------

// SHADERS ------
#define RB_RENDER_MAX_POST_DATA         2
#define RB_RENDER_RENDER_TARGET_TARGETS 2
// -------------

// CLUSTERED (Z-BINNING) ------
#define RB_RENDER_TILES_X 64
#define RB_RENDER_TILES_Y 36

#define RB_RENDER_ZBINS 4096

#define RB_RENDER_MAX_LIGHTS 4096 // Increase if you need more lights
#define RB_RENDER_MAX_DECALS 4096 // Increase if you need more decals

#define RB_RENDER_TILE_THREADS 64
// ----------------

// OCCLUSION ------
#define RB_RENDER_OCCLUSION_THREADS    8U
#define RB_RENDER_MAX_OCCLUSION_MESHES 32768U
// ----------------

// THREADING ------
#define RB_RENDER_MAX_THREADS    16U
#define RB_RENDER_MAX_CONTEXTS   (RB_RENDER_MAX_THREADS + 2U)
#define RB_RENDER_MIN_LATE_DRAWS 16U

#define RB_RENDER_CACHE_LINE 64U
// ----------------

// PROFILER ------
#define RB_RENDER_PROFILER_FRAMES  4U
#define RB_RENDER_PROFILER_QUERIES 256U // Timestamps per frame
// ----------------

// CAMERA -----
// Add more layers if needed, you can then check if the camera should draw your model by checking if the layer is enabled
#define RB_RENDER_CAMERA_LAYERS(flag) \
	flag(LAYER_1, 1) \
	    flag(LAYER_2, 2)
// ----------------