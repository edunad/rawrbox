
#include <rawrbox/render/materials/lit.hpp>
#include <rawrbox/render/plugins/clustered.hpp>
#include <rawrbox/render/plugins/shadows.hpp>

namespace rawrbox {
	// STATIC DATA ----
	bool MaterialLit::_built = false;
	// ----------------

	void MaterialLit::init() {
		const std::string id = "Model::Lit";

		if (!rawrbox::MaterialLit::_built) {
			this->_logger->info("Building {} material..", fmt::styled(id, fmt::fg(fmt::color::azure)));

			this->createPipelines(id, vertexBufferType::vLayout());
			rawrbox::MaterialLit::_built = true;
		}

		this->setupPipelines(id);
	}

	void MaterialLit::createPipelines(const std::string& id, const std::vector<Diligent::LayoutElement>& layout, const Diligent::ShaderMacroHelper& helper) {
		rawrbox::ClusteredPlugin* cluster = rawrbox::RENDERER->getPlugin<rawrbox::ClusteredPlugin>("Clustered");
		if (cluster == nullptr) RAWRBOX_CRITICAL("This material requires the `Clustered` renderer plugin");

		// PIPELINE ----
		rawrbox::PipeSettings settings;
		settings.pVS = "materials/model/lit/lit.vsh";
		settings.pPS = "materials/model/lit/lit.psh";
		settings.renderTargets = RB_RENDER_RENDER_TARGET_TARGETS; // COLOR + GPUPick
		settings.cull = Diligent::CULL_MODE_FRONT;
		settings.macros = cluster->getClusterMacros() + helper;

		rawrbox::ShadowPlugin* shadows = rawrbox::RENDERER->getPlugin<rawrbox::ShadowPlugin>("Shadows");
		if (shadows != nullptr) {
			settings.macros += shadows->getShadowMacros();
			shadows->createCasterPipeline(id, layout, helper, true);
		}

		settings.signatures = {rawrbox::BindlessManager::signature};
		if (helper.Find("INSTANCED") != nullptr)
			settings.signatures.push_back(rawrbox::BindlessManager::instanceSignature);

		settings.layout = layout;
		// -------------------

		settings.fill = Diligent::FILL_MODE_SOLID;
		rawrbox::PipelineUtils::createPipeline(id, settings);

		settings.blending = {Diligent::BLEND_FACTOR_SRC_ALPHA, Diligent::BLEND_FACTOR_INV_SRC_ALPHA};
		rawrbox::PipelineUtils::createPipeline(id + "::Alpha", settings);

		settings.fill = Diligent::FILL_MODE_SOLID;
		settings.cull = Diligent::CULL_MODE_BACK;
		settings.blending = {};
		rawrbox::PipelineUtils::createPipeline(id + "::CullBack", settings);

		settings.blending = {Diligent::BLEND_FACTOR_SRC_ALPHA, Diligent::BLEND_FACTOR_INV_SRC_ALPHA};
		rawrbox::PipelineUtils::createPipeline(id + "::CullBack::Alpha", settings);

		settings.cull = Diligent::CULL_MODE_NONE;
		settings.blending = {};
		rawrbox::PipelineUtils::createPipeline(id + "::CullNone", settings);

		settings.blending = {Diligent::BLEND_FACTOR_SRC_ALPHA, Diligent::BLEND_FACTOR_INV_SRC_ALPHA};
		rawrbox::PipelineUtils::createPipeline(id + "::CullNone::Alpha", settings);
		// -----
	}
} // namespace rawrbox