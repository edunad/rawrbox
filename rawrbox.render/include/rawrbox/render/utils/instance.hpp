#pragma once

#include <RefCntAutoPtr.hpp>

#include <Buffer.h>

namespace rawrbox {
	class InstanceUtils {
	protected:
		static Diligent::RefCntAutoPtr<Diligent::IBuffer> _indices; // Shared indices buffer across instances

	public:
		static void init();
		static void shutdown();

		// UTILS ----
		[[nodiscard]] static Diligent::IBuffer* getIndices();
		// ----------------
	};
} // namespace rawrbox