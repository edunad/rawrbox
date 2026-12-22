#include "include/camera.fxh"
#include "plugins/clustered/include/decal_uniforms.fxh"
#include "plugins/clustered/include/light_uniforms.fxh"
#include "include/math.fxh"

#define WRITE_TILES
#include "plugins/clustered/include/binning.fxh"

struct TileFrustum {
	float4 planes[4];
};

float3 GetTileCorner(float2 uv, float depth) {
	float4 view = mul(float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, depth, 1.0), SCamera.projInv);
	return view.xyz / view.w;
}

TileFrustum GetTileFrustum(uint2 tile) {
	float2 low = float2(tile) / float2(TILES_X, TILES_Y);
	float2 high = float2(tile + 1) / float2(TILES_X, TILES_Y);
	float2 corners[4] = {low, float2(high.x, low.y), high, float2(low.x, high.y)};

	float3 front[4];
	float3 back[4];
	float3 center = 0.0;

	for (uint corner = 0; corner < 4; corner++) {
		front[corner] = GetTileCorner(corners[corner], 0.0);
		back[corner] = GetTileCorner(corners[corner], 0.5);
		center += (front[corner] + back[corner]) / 8.0;
	}

	TileFrustum frustum;
	for (uint i = 0; i < 4; i++) {
		float3 normal = normalize(cross(back[i] - front[i], back[(i + 1) % 4] - back[i]));
		float4 plane = float4(normal, -dot(normal, back[i]));

		frustum.planes[i] = dot(plane, float4(center, 1.0)) < 0.0 ? -plane : plane;
	}

	return frustum;
}

bool SphereInTile(float4 viewSphere, TileFrustum frustum) {
	for (uint i = 0; i < 4; i++) {
		if (dot(frustum.planes[i], float4(viewSphere.xyz, 1.0)) < -viewSphere.w) return false;
	}

	return true;
}

groupshared float4 gPlanes[4];

[numthreads(TILE_THREADS, 1, 1)]
void main(uint3 groupId : SV_GroupID, uint3 groupThreadId : SV_GroupThreadID) {
	uint tileIndex = groupId.x;
	bool decals = groupId.z != 0;
	uint bin = groupId.y * TILE_THREADS + groupThreadId.x;

	// Build the tile frustum once per group ---
	if (groupThreadId.x == 0) {
		TileFrustum tileFrustum = GetTileFrustum(uint2(tileIndex % TILES_X, tileIndex / TILES_X));
		for (uint p = 0; p < 4; p++) {
			gPlanes[p] = tileFrustum.planes[p];
		}
	}

	GroupMemoryBarrierWithGroupSync();
	// ----

	uint total = decals ? TOTAL_DECALS : TOTAL_LIGHTS;
	uint first = bin * BIN_BITS;
	if (first >= total) return;

	TileFrustum frustum;
	for (uint p = 0; p < 4; p++) {
		frustum.planes[p] = gPlanes[p];
	}

	uint count = min(total - first, BIN_BITS);
	uint mask = 0;

	for (uint i = 0; i < count; i++) {
		float4 sphere = decals ? DecalBounds[first + i] : LightBounds[first + i];
		if (sphere.w < 0.0) continue; // Skip directional

		if (SphereInTile(sphere, frustum)) mask |= 1u << i;
	}

	if (decals) { // TODO: Add bin type?
		DecalTiles[tileIndex * DECAL_BINS + bin] = mask;
	} else {
		LightTiles[tileIndex * LIGHT_BINS + bin] = mask;
	}
}
