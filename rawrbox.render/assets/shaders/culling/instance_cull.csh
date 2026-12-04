#include "include/instance.fxh"

struct InstanceCullStruct {
	float4 clip[4];
	float4 center;
	float4 extents;

	uint4 settings;
	uint4 hiz;
};

struct OcclusionMesh {
	Instance bounds;
	uint4 draw;
};

ConstantBuffer<InstanceCullStruct> CullConstants;
StructuredBuffer<OcclusionMesh> Meshes;

RWStructuredBuffer<uint> VisibleInstances;
RWStructuredBuffer<uint> Visibility;

RWByteAddressBuffer DrawArgs;
Texture2D<float> HiZ;

bool IsVisible(float3x4 world, bool occlusion) {
	// FRUSTUM CHECK ---
	float4 corners[8];
	uint outside = 0x3Fu;

	[unroll]
	for (uint corner = 0; corner < 8; corner++) {
		float3 local = CullConstants.center.xyz + CullConstants.extents.xyz * float3((corner & 1u) != 0u ? 1.0 : -1.0, (corner & 2u) != 0u ? 1.0 : -1.0, (corner & 4u) != 0u ? 1.0 : -1.0);
		float4 pos = float4(mul(world, float4(local, 1.0)), 1.0);
		float4 clip = float4(dot(CullConstants.clip[0], pos), dot(CullConstants.clip[1], pos), dot(CullConstants.clip[2], pos), dot(CullConstants.clip[3], pos));

		uint planes = (clip.x < -clip.w ? 1u : 0u) | (clip.x > clip.w ? 2u : 0u) | (clip.y < -clip.w ? 4u : 0u) | (clip.y > clip.w ? 8u : 0u) | (clip.z < -clip.w ? 16u : 0u) | (clip.z > clip.w ? 32u : 0u);
		outside &= planes;
		corners[corner] = clip;
	}

	uint mips = CullConstants.settings.w;
	if (outside != 0u) return false;
	if (!occlusion || mips == 0u) return true;
	// ------

	// HI-Z ---
	float2 ndcMin = 1e30;
	float2 ndcMax = -1e30;
	float depth = 1.0;
	bool crossing = false;

	[unroll]
	for (uint corner = 0; corner < 8; corner++) {
		float4 clip = corners[corner];
		crossing = crossing || clip.w <= 1e-5;

		float2 ndc = clip.xy / max(clip.w, 1e-5);
		ndcMin = min(ndcMin, ndc);
		ndcMax = max(ndcMax, ndc);
		depth = min(depth, clip.z / max(clip.w, 1e-5));
	}

	if (crossing) return true;

	// 3x3 MIP check ---
	int2 size = int2(CullConstants.hiz.xy);
	int2 pixelMin = min(int2(saturate(float2(ndcMin.x, -ndcMax.y) * 0.5 + 0.5) * float2(size)), size - 1);
	int2 pixelMax = min(int2(saturate(float2(ndcMax.x, -ndcMin.y) * 0.5 + 0.5) * float2(size)), size - 1);

	int2 extent = pixelMax - pixelMin + 1;
	uint mip = uint(clamp(int(ceil(log2(float(max(extent.x, extent.y))))) - 2, 0, int(mips) - 1));

	int2 dims = max(size >> (mip + 1u), 1);
	int2 texelMin = min(pixelMin >> (mip + 1u), dims - 1);
	int2 texelMax = min(pixelMax >> (mip + 1u), dims - 1);

	float far = 0.0;
	for (int y = texelMin.y; y <= texelMax.y; y++) {
		for (int x = texelMin.x; x <= texelMax.x; x++) {
			far = max(far, HiZ.Load(int3(x, y, int(mip))));
		}
	}

	return depth <= far;
	// ------
}

void AppendInstance(uint record, uint index) {
	uint slot;
	DrawArgs.InterlockedAdd(record * DRAW_ARGS * 4u + 4u, 1u, slot);
	VisibleInstances[record * CullConstants.hiz.z + slot] = index;
}

void WriteRecord(uint record, uint4 draw, bool visible) {
	DrawArgs.Store4(record * DRAW_ARGS * 4u, uint4(draw.x, visible ? 1u : 0u, draw.y, draw.z));
	DrawArgs.Store(record * DRAW_ARGS * 4u + 16u, 0u);
}

[numthreads(CULL_THREADS, 1, 1)]
void CullInstances(uint3 id : SV_DispatchThreadID) {
	if (id.x >= CullConstants.settings.x) return;

	bool occlusion = CullConstants.settings.y != 0u;
	bool visible = IsVisible(GetInstanceMatrix(Instances[id.x]), occlusion);

	if (!occlusion) {
		if (visible) AppendInstance(FRAME_RECORD, id.x);
		return;
	}

	bool last = id.x < CullConstants.hiz.w && Visibility[id.x] != 0u;
	Visibility[id.x] = visible ? 1u : 0u;
	if (!visible) return;

	AppendInstance(EARLY_RECORD, id.x);
	if (!last) AppendInstance(FRAME_RECORD, id.x);
}

[numthreads(CULL_THREADS, 1, 1)]
void CullMeshes(uint3 id : SV_DispatchThreadID) {
	if (id.x >= CullConstants.settings.x) return;

	OcclusionMesh mesh = Meshes[id.x];
	uint slot = mesh.bounds.data.x;

	bool visible = IsVisible(GetInstanceMatrix(mesh.bounds), true);
	bool last = mesh.bounds.data.y != 0u || Visibility[slot] != 0u;

	Visibility[slot] = visible ? 1u : 0u;

	WriteRecord(slot * RECORDS + FRAME_RECORD, mesh.draw, visible && !last);
	WriteRecord(slot * RECORDS + EARLY_RECORD, mesh.draw, visible);
}