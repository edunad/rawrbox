#pragma once

#include <rawrbox/math/bbox.hpp>
#include <rawrbox/math/matrix4x4.hpp>
#include <rawrbox/math/vector2.hpp>
#include <rawrbox/math/vector4.hpp>
#include <rawrbox/render/models/instance.hpp>
#include <rawrbox/utils/logger.hpp>

#include <RefCntAutoPtr.hpp>

#include <Buffer.h>
#include <DeviceContext.h>
#include <PipelineState.h>
#include <ShaderResourceBinding.h>
#include <Texture.h>

#include <array>
#include <limits>
#include <memory>
#include <mutex>
#include <vector>

namespace Diligent {
	class VariableSizeAllocationsManager;
} // namespace Diligent

namespace rawrbox {
	class CameraBase;

	class OcclusionDraw {
	public:
		OcclusionDraw() = default;
		OcclusionDraw(const OcclusionDraw&) = default;
		OcclusionDraw(OcclusionDraw&&) = default;
		OcclusionDraw& operator=(const OcclusionDraw&) = default;
		OcclusionDraw& operator=(OcclusionDraw&&) = default;
		virtual ~OcclusionDraw() = default;

		virtual void drawLate() = 0;
		virtual void drawTransparent() {}
	};

	struct OcclusionLateDraw {
		rawrbox::OcclusionDraw* draw = nullptr;
		bool transparent = false;
	};

	struct CullConstants {
		std::array<rawrbox::Vector4f, 4> clip = {};

		rawrbox::Vector4f center = {};
		rawrbox::Vector4f extents = {};
		rawrbox::Vector4u settings = {};
		rawrbox::Vector4u hiz = {};
	};

	struct CullVariables {
		Diligent::IShaderResourceVariable* constants = nullptr;
		Diligent::IShaderResourceVariable* instances = nullptr;
		Diligent::IShaderResourceVariable* visibleInstances = nullptr;
		Diligent::IShaderResourceVariable* visibility = nullptr;
		Diligent::IShaderResourceVariable* drawArgs = nullptr;
		Diligent::IShaderResourceVariable* hiz = nullptr;
	};

	struct OcclusionMesh {
		rawrbox::Instance bounds = {};
		rawrbox::Vector4u draw = {};
	};

	struct OcclusionInstances {
		Diligent::IBuffer* instances = nullptr;
		Diligent::IBuffer* visibility = nullptr;
		Diligent::IBuffer* visible = nullptr;
		Diligent::IBuffer* args = nullptr;

		rawrbox::Matrix4x4 matrix = {};
		rawrbox::BBOX bounds = {};
		rawrbox::Vector4u draw = {};

		uint32_t total = 0;
		uint32_t capacity = 0;
		uint32_t previous = 0;
	};

	class Occlusion {
	public:
		static constexpr uint32_t CULL_THREADS = 256U;
		static constexpr uint32_t CULL_MAX_GROUPS = 65535U;

		static constexpr uint32_t DRAW_ARGS = 5U;
		static constexpr uint32_t RECORDS = 2U;

		static constexpr uint32_t FRAME_RECORD = 0U;
		static constexpr uint32_t EARLY_RECORD = 1U;

		static constexpr uint32_t NO_SLOT = std::numeric_limits<uint32_t>::max();

	protected:
		Diligent::IPipelineState* _depthReduceProgram = nullptr;
		Diligent::IPipelineState* _reduceProgram = nullptr;

		Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> _depthBind;
		Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> _reduceBind;

		// HI-Z ----
		Diligent::RefCntAutoPtr<Diligent::ITexture> _hiz;
		std::vector<Diligent::RefCntAutoPtr<Diligent::ITextureView>> _mips = {};

		rawrbox::Vector2u _size = {};

		bool _built = false;
#ifdef _DEBUG
		bool _frozen = false;
#endif
		// -----------

		// CULLING ---
		Diligent::IPipelineState* _cullProgram = nullptr;
		Diligent::IPipelineState* _meshProgram = nullptr;

		std::vector<Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding>> _cullBinds = {};
		std::vector<rawrbox::CullVariables> _cullVariables = {};
		Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> _meshBind;
		// -----------

		// MESHES ---
		static Diligent::VariableSizeAllocationsManager _slots;
		static std::mutex _slotLock;

		Diligent::RefCntAutoPtr<Diligent::IBuffer> _meshes;
		Diligent::RefCntAutoPtr<Diligent::IBuffer> _visibility;
		Diligent::RefCntAutoPtr<Diligent::IBuffer> _args;
		// -----------

		// QUEUES ---
		std::vector<std::vector<rawrbox::OcclusionMesh>> _meshQueue = {};
		std::vector<std::vector<rawrbox::OcclusionInstances>> _instanceQueue = {};
		std::vector<std::vector<rawrbox::OcclusionDraw*>> _lateDraw = {};
		std::vector<std::vector<rawrbox::OcclusionDraw*>> _transparentDraw = {};

		std::vector<rawrbox::OcclusionLateDraw> _late = {};
		std::vector<Diligent::StateTransitionDesc> _barriers = {};
		// -----------

		bool _enabled = true;
		bool _recording = false;

		// LOGGER ------
		std::unique_ptr<rawrbox::Logger> _logger = std::make_unique<rawrbox::Logger>("RawrBox-Occlusion");
		// -------------

		[[nodiscard]] virtual uint32_t getQueueIndex() const;
		[[nodiscard]] virtual rawrbox::CullConstants getConstants(const rawrbox::Matrix4x4& world, const rawrbox::BBOX& bounds) const;
		[[nodiscard]] static std::array<uint32_t, DRAW_ARGS> getRecord(const rawrbox::Vector4u& draw);

		virtual void dispatch(const rawrbox::OcclusionInstances& batch, bool occlusion);

	public:
		Occlusion() = default;
		Occlusion(Occlusion&&) = delete;
		Occlusion& operator=(Occlusion&&) = delete;
		Occlusion(const Occlusion&) = delete;
		Occlusion& operator=(const Occlusion&) = delete;
		virtual ~Occlusion();

		virtual void upload(const rawrbox::CameraBase& camera);
		virtual void resize(const rawrbox::Vector2u& size);

		// SLOTS ---
		[[nodiscard]] static uint32_t allocateSlots(uint32_t count);
		static void freeSlots(uint32_t slot, uint32_t count);
		// -----------

		// PASSES ---
		virtual void begin();
		virtual void end(const rawrbox::CameraBase& camera);

		virtual void queue(rawrbox::OcclusionDraw& draw);
		virtual void queueTransparent(rawrbox::OcclusionDraw& draw);
		virtual void queue(const rawrbox::OcclusionMesh& mesh);
		virtual void queue(const rawrbox::OcclusionInstances& batch);

		virtual void cull(const rawrbox::OcclusionInstances& batch);
		virtual void prepareParallel(Diligent::IDeviceContext& context);
		// -----------

		[[nodiscard]] virtual bool isRecording() const;

		[[nodiscard]] virtual Diligent::ITextureView* getHiZ() const;
		[[nodiscard]] virtual const rawrbox::Vector2u& getSize() const;
		[[nodiscard]] virtual uint32_t getMips() const;
		[[nodiscard]] virtual Diligent::IBuffer* getArgs() const;

		virtual void setEnabled(bool enabled);
		[[nodiscard]] virtual bool isEnabled() const;
	};
} // namespace rawrbox