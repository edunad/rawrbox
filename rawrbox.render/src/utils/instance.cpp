#include <rawrbox/render/models/instance.hpp>
#include <rawrbox/render/static.hpp>
#include <rawrbox/render/utils/barrier.hpp>
#include <rawrbox/render/utils/instance.hpp>

#include <numeric>
#include <vector>

namespace rawrbox {
	// STATIC DATA ----
	Diligent::RefCntAutoPtr<Diligent::IBuffer> InstanceUtils::_indices;
	// ----------------

	void InstanceUtils::init() {
		if (InstanceUtils::_indices != nullptr) return;

		std::vector<uint32_t> indices(static_cast<size_t>(rawrbox::MAX_INSTANCES));
		std::ranges::iota(indices, 0U);

		Diligent::BufferDesc desc;
		desc.Name = "RawrBox::Buffer::Instance::Indices";
		desc.Usage = Diligent::USAGE_IMMUTABLE;
		desc.BindFlags = Diligent::BIND_VERTEX_BUFFER;
		desc.Size = indices.size() * sizeof(uint32_t);

		const Diligent::BufferData indicesData(indices.data(), desc.Size);
		rawrbox::RENDERER->device()->CreateBuffer(desc, &indicesData, &InstanceUtils::_indices);
		if (InstanceUtils::_indices == nullptr) RAWRBOX_CRITICAL("Failed to create instance indices buffer");

		// Barrier ----
		rawrbox::BarrierUtils::barrier({{InstanceUtils::_indices, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_VERTEX_BUFFER, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE}});
		// ------------
	}

	void InstanceUtils::shutdown() {
		RAWRBOX_DESTROY(InstanceUtils::_indices);
	}

	// UTILS ----
	Diligent::IBuffer* InstanceUtils::getIndices() {
		if (InstanceUtils::_indices == nullptr) RAWRBOX_CRITICAL("Instance indices not initialized! Did you call 'InstanceUtils::init'?");
		return InstanceUtils::_indices;
	}
	// ----------------
} // namespace rawrbox