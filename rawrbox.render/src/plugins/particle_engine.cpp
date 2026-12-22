#include <rawrbox/math/utils/math.hpp>
#include <rawrbox/render/particles/emitter.hpp>
#include <rawrbox/render/plugins/particle_engine.hpp>
#include <rawrbox/render/static.hpp>

namespace rawrbox {
	ParticleEnginePlugin::~ParticleEnginePlugin() {
		RAWRBOX_DESTROY(this->_signature);
		RAWRBOX_DESTROY(this->_drawSignature);
	}

	void ParticleEnginePlugin::initialize(const rawrbox::Vector2u& /*size*/) {
		this->createSignatures();
	}

	void ParticleEnginePlugin::createSignatures() {
		if (this->_signature != nullptr || this->_drawSignature != nullptr) RAWRBOX_CRITICAL("Signatures already bound!");

		std::vector<Diligent::PipelineResourceDesc> resources = {
		    // CAMERA ------
		    {Diligent::SHADER_TYPE_COMPUTE, "Camera", 1, Diligent::SHADER_RESOURCE_TYPE_CONSTANT_BUFFER, Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC, Diligent::PIPELINE_RESOURCE_FLAG_NO_DYNAMIC_BUFFERS},
		    {Diligent::SHADER_TYPE_COMPUTE, "SCamera", 1, Diligent::SHADER_RESOURCE_TYPE_CONSTANT_BUFFER, Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC, Diligent::PIPELINE_RESOURCE_FLAG_NO_DYNAMIC_BUFFERS},
		    // --------------

		    // PARTICLES ---
		    {Diligent::SHADER_TYPE_COMPUTE, "EmitterConstants", 1, Diligent::SHADER_RESOURCE_TYPE_CONSTANT_BUFFER, Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE, Diligent::PIPELINE_RESOURCE_FLAG_NO_DYNAMIC_BUFFERS},
		    {Diligent::SHADER_TYPE_COMPUTE, "Particles", 1, Diligent::SHADER_RESOURCE_TYPE_BUFFER_UAV, Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE, Diligent::PIPELINE_RESOURCE_FLAG_NO_DYNAMIC_BUFFERS},
		    // ------------
		};

		// Compute signature ---
		Diligent::PipelineResourceSignatureDesc PRSDesc;
		PRSDesc.Name = "RawrBox::SIGNATURE::Particles";
		PRSDesc.BindingIndex = 0;

		PRSDesc.ImmutableSamplers = nullptr;
		PRSDesc.NumImmutableSamplers = 0;

		PRSDesc.Resources = resources.data();
		PRSDesc.NumResources = static_cast<uint8_t>(resources.size());

		rawrbox::RENDERER->device()->CreatePipelineResourceSignature(PRSDesc, &this->_signature);
		// ----------------------

		// Draw signature ---
		PRSDesc.Name = "RawrBox::SIGNATURE::Particles::Draw";
		PRSDesc.BindingIndex = 1;

		resources = {
		    {Diligent::SHADER_TYPE_VERTEX, "Particles", 1, Diligent::SHADER_RESOURCE_TYPE_BUFFER_SRV, Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE, Diligent::PIPELINE_RESOURCE_FLAG_NO_DYNAMIC_BUFFERS},
		    {Diligent::SHADER_TYPE_GEOMETRY, "EmitterConstants", 1, Diligent::SHADER_RESOURCE_TYPE_CONSTANT_BUFFER, Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE, Diligent::PIPELINE_RESOURCE_FLAG_NO_DYNAMIC_BUFFERS},
		};

		PRSDesc.Resources = resources.data();
		PRSDesc.NumResources = static_cast<uint8_t>(resources.size());

		rawrbox::RENDERER->device()->CreatePipelineResourceSignature(PRSDesc, &this->_drawSignature);
		// ----------------
	}

	void ParticleEnginePlugin::createPipelines() {
		rawrbox::PipeComputeSettings settings;
		settings.signatures = {this->_signature};

		// PROCESS -----
		settings.pCS = "plugins/particle_engine/particles.csh";
		this->_updateProgram = rawrbox::PipelineUtils::createComputePipeline("ParticleEngine::Process", settings);
		// ---------
	}

	void ParticleEnginePlugin::upload() {
		if (this->_signature == nullptr || this->_drawSignature == nullptr) RAWRBOX_CRITICAL("Plugin not initialized!");

		// Compute bind ---
		this->_signature->GetStaticVariableByName(Diligent::SHADER_TYPE_COMPUTE, "Camera")->Set(rawrbox::CameraBase::uniforms);
		this->_signature->GetStaticVariableByName(Diligent::SHADER_TYPE_COMPUTE, "SCamera")->Set(rawrbox::CameraBase::staticUniforms);
		// ----------------

		this->createPipelines();
	}

	void ParticleEnginePlugin::preRender(const rawrbox::CameraBase& camera) {
		if (&camera != rawrbox::MAIN_CAMERA) return; // Simulate once per frame
		if (this->_signature == nullptr) RAWRBOX_CRITICAL("Plugin not uploaded!");

		Diligent::IDeviceContext* context = rawrbox::RENDERER->context();

		// Upload ----
		this->_barriers.clear();

		for (const rawrbox::EmitterBase* emitter : this->_registeredEmitters) {
			if (emitter == nullptr || !emitter->isEnabled() || emitter->isPaused()) continue;

			Diligent::IBuffer* uniforms = emitter->getUniformBuffer();
			context->UpdateBuffer(uniforms, 0, sizeof(rawrbox::EmitterUniforms), &emitter->getUniform(), Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

			this->_barriers.emplace_back(uniforms, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_CONSTANT_BUFFER, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
			this->_barriers.emplace_back(emitter->getData(), Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::RESOURCE_STATE_UNORDERED_ACCESS, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
		}

		if (this->_barriers.empty()) return;
		rawrbox::BarrierUtils::barrier(this->_barriers);
		// --------

		// Simulate ----
		context->SetPipelineState(this->_updateProgram);
		for (const rawrbox::EmitterBase* emitter : this->_registeredEmitters) {
			if (emitter == nullptr || !emitter->isEnabled() || emitter->isPaused()) continue;

			context->CommitShaderResources(emitter->getBind(false), Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);
			context->DispatchCompute({rawrbox::MathUtils::divideRound<uint32_t>(emitter->maxParticles(), 256), 1, 1});
		}
		// --------

		// READ ----
		this->_barriers.clear();
		for (const rawrbox::EmitterBase* emitter : this->_registeredEmitters) {
			if (emitter == nullptr || !emitter->isEnabled() || emitter->isPaused()) continue;

			this->_barriers.emplace_back(emitter->getData(), Diligent::RESOURCE_STATE_UNORDERED_ACCESS, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
		}

		rawrbox::BarrierUtils::barrier(this->_barriers);
		// --------
	}

	Diligent::IPipelineResourceSignature* ParticleEnginePlugin::getSignature(bool draw) const { return draw ? this->_drawSignature : this->_signature; }

	// REGISTER ----
	void ParticleEnginePlugin::registerEmitter(rawrbox::EmitterBase* em) {
		this->_registeredEmitters.push_back(em);
	}

	void ParticleEnginePlugin::unregisterEmitter(rawrbox::EmitterBase* em) {
		for (auto it = this->_registeredEmitters.begin(); it != this->_registeredEmitters.end();) {
			if ((*it) != nullptr && (*it) == em) {
				it = this->_registeredEmitters.erase(it);
				continue;
			}

			++it;
		}
	}
	// -------------

	std::string ParticleEnginePlugin::getID() { return "ParticleEngine"; }
	// ----
} // namespace rawrbox