#include <rawrbox/render/materials/instanced.hpp>
#include <rawrbox/render/models/instanced.hpp>
#include <rawrbox/render/models/mesh.hpp>

#include <catch2/catch_test_macros.hpp>

#include <vector>

namespace rawrbox {
	class TestInstancedModel : public rawrbox::InstancedModel<rawrbox::MaterialInstanced> {
	public:
		using rawrbox::InstancedModel<rawrbox::MaterialInstanced>::InstancedModel;
		using rawrbox::InstancedModel<rawrbox::MaterialInstanced>::useGPUCulling;
	};

	class TestModel : public rawrbox::Model<rawrbox::MaterialUnlit> {
	public:
		TestModel() { this->_uploadType = rawrbox::UploadType::FIXED_DYNAMIC; }
		[[nodiscard]] bool isUploaded() const override { return true; }
	};

	static rawrbox::Mesh<> createTestTriangle(float x) {
		rawrbox::Mesh<> mesh = {};
		mesh.vertices = {rawrbox::VertexUVData({x, 0.F, 0.F}, {}), rawrbox::VertexUVData({x + 1.F, 1.F, 0.F}, {}), rawrbox::VertexUVData({x, 1.F, 1.F}, {})};
		mesh.indices = {0, 1, 2};
		mesh.totalVertex = 3;
		mesh.totalIndex = 3;
		mesh.setMergeable(false);

		return mesh;
	}
} // namespace rawrbox

TEST_CASE("Mesh should behave as expected", "[rawrbox::Mesh]") {
	rawrbox::Mesh<> a = {};
	rawrbox::Mesh<> b = {};

	SECTION("rawrbox::Mesh::canMerge") {
		REQUIRE(a.canMerge(b));

		b.setMergeable(false);
		REQUIRE_FALSE(a.canMerge(b));
	}

	SECTION("rawrbox::Mesh::canMerge keeps the culling") {
		b.setCulling(Diligent::CULL_MODE_NONE);
		REQUIRE_FALSE(a.canMerge(b));

		a.setCulling(Diligent::CULL_MODE_NONE);
		REQUIRE(a.canMerge(b));
	}

	SECTION("rawrbox::Mesh::canMerge keeps the material factors") {
		b.setAlphaCutoff(0.1F);
		REQUIRE_FALSE(a.canMerge(b));
		b.setAlphaCutoff(a.textures.alphaCutoff);
		REQUIRE(a.canMerge(b));

		b.textures.roughnessFactor = 0.2F;
		REQUIRE_FALSE(a.canMerge(b));
		b.textures.roughnessFactor = a.textures.roughnessFactor;

		b.textures.metalnessFactor = 0.2F;
		REQUIRE_FALSE(a.canMerge(b));
		b.textures.metalnessFactor = a.textures.metalnessFactor;

		b.textures.emissionFactor = 4.F;
		REQUIRE_FALSE(a.canMerge(b));
	}
}

TEST_CASE("Model should behave as expected", "[rawrbox::Model]") {
	rawrbox::TestModel model = {};
	model.addMesh(rawrbox::createTestTriangle(0.F));
	model.addMesh(rawrbox::createTestTriangle(10.F));
	model.flattenMeshes();

	SECTION("rawrbox::Model::updateVertexRange keeps the bounds") {
		REQUIRE(model.getShadowBounds().max == rawrbox::Vector3f(11.F, 1.F, 1.F));

		model.mesh()->vertices[4].position = {20.F, 5.F, 0.F};
		model.updateVertexRange(4, 1);
		REQUIRE(model.getShadowBounds().min == rawrbox::Vector3f(0.F, 0.F, 0.F));
		REQUIRE(model.getShadowBounds().max == rawrbox::Vector3f(20.F, 5.F, 1.F));
	}
}

TEST_CASE("InstancedModel should behave as expected", "[rawrbox::InstancedModel]") {
	rawrbox::TestInstancedModel model = {};
	model.setInstances(std::vector<rawrbox::Instance>(100));

	SECTION("rawrbox::InstancedModel::getDrawCount") {
		REQUIRE(model.getDrawCount() == 100);

		model.setLimit(10);
		REQUIRE(model.count() == 100);
		REQUIRE(model.getDrawCount() == 10);

		model.setLimit(0);
		REQUIRE(model.getDrawCount() == 0);

		model.setLimit(rawrbox::MAX_INSTANCES);
		REQUIRE(model.getDrawCount() == 100);
	}

	SECTION("rawrbox::InstancedModel::useGPUCulling respects the limit") {
		model.setGPUCullThreshold(64);
		REQUIRE(model.useGPUCulling());

		model.setLimit(10);
		REQUIRE_FALSE(model.useGPUCulling());
	}

	SECTION("rawrbox::InstancedModel::getInstanceBounds updateRange") {
		model.setCullBounds(rawrbox::BBOX({-1.F, -1.F, -1.F}, {1.F, 1.F, 1.F}));
		REQUIRE(model.getInstanceBounds().max == rawrbox::Vector3f(1.F, 1.F, 1.F));

		model.getInstance(3).setMatrix(rawrbox::Matrix4x4::mtxSRT({1.F, 1.F, 1.F}, {0.F, 0.F, 0.F, 1.F}, {5.F, 0.F, 0.F}));
		model.updateRange(3);
		REQUIRE(model.getInstanceBounds().max == rawrbox::Vector3f(6.F, 1.F, 1.F));
	}

	SECTION("rawrbox::InstancedModel::getDirty") {
		const uint32_t dirty = model.getDirty();

		model.updateRange(0, 1);
		REQUIRE(model.getDirty() == dirty);

		model.setTemplate({});
		REQUIRE(model.getDirty() != dirty);
	}

	SECTION("rawrbox::InstancedModel::getShadowHash") {
		const uint64_t hash = model.getShadowHash();
		REQUIRE(model.getShadowHash() == hash);

		model.updateRange(4, 0);
		REQUIRE(model.getShadowHash() == hash);

		model.updateRange(4, 2);
		const uint64_t moved = model.getShadowHash();
		REQUIRE(moved != hash);

		model.setLimit(10);
		REQUIRE(model.getShadowHash() != moved);
	}

	SECTION("rawrbox::InstancedModel::getShadowHash of shared instances") {
		rawrbox::TestInstancedModel shared = {};
		shared.shareInstances(&model);

		const uint64_t hash = shared.getShadowHash();
		model.updateRange(0, 1);
		REQUIRE(shared.getShadowHash() != hash);
	}
}