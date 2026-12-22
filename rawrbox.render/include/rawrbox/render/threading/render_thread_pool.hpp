#pragma once

#include <rawrbox/utils/logger.hpp>

#include <RefCntAutoPtr.hpp>

#include <CommandList.h>
#include <DeviceContext.h>

#include <condition_variable>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <thread>
#include <vector>

namespace rawrbox {
	class RenderThreadPool {
	public:
		using SetupFunc = std::function<void(Diligent::IDeviceContext& context)>;
		using RecordFunc = std::function<void(Diligent::IDeviceContext& context, uint32_t begin, uint32_t end)>;

	protected:
		struct Slot {
			Diligent::RefCntAutoPtr<Diligent::IDeviceContext> context;
			uint32_t index = 0;
			std::string label;

			Diligent::RefCntAutoPtr<Diligent::ICommandList> commandList;
			std::exception_ptr error = nullptr;

			uint32_t begin = 0;
			uint32_t end = 0;

			bool dirty = false;
		};

		struct Job {
			const rawrbox::RenderThreadPool::RecordFunc* record = nullptr;
			const rawrbox::RenderThreadPool::SetupFunc* setup = nullptr;

			uint32_t parts = 0;
		};

		class RecordingScope {
		public:
			RecordingScope(Diligent::IDeviceContext& context, uint32_t index);
			RecordingScope(const RecordingScope&) = delete;
			RecordingScope(RecordingScope&&) = delete;
			RecordingScope& operator=(const RecordingScope&) = delete;
			RecordingScope& operator=(RecordingScope&&) = delete;
			~RecordingScope();
		};

		static thread_local bool RECORDING;
		static thread_local Diligent::IDeviceContext* CONTEXT;
		static thread_local uint32_t CONTEXT_INDEX;

		Diligent::RefCntAutoPtr<Diligent::IDeviceContext> _immediate;

		std::vector<rawrbox::RenderThreadPool::Slot> _slots = {};
		std::vector<std::thread> _workers = {};
		std::vector<Diligent::ICommandList*> _executeList = {};
		std::vector<uint32_t> _bounds = {};

		std::thread::id _owner;

		std::mutex _mutex;
		std::condition_variable _wake;
		std::condition_variable _done;

		rawrbox::RenderThreadPool::Job _job = {};
		uint64_t _generation = 0;
		uint32_t _pending = 0;

		bool _stop = false;

		std::unique_ptr<rawrbox::Logger> _logger = std::make_unique<rawrbox::Logger>("RawrBox-RenderThreadPool");

		void workerMain(size_t slotIndex);
		void runJob(rawrbox::RenderThreadPool::Slot& slot, const rawrbox::RenderThreadPool::Job& job) const;

		[[nodiscard]] static uint32_t split(std::vector<uint32_t>& bounds, uint32_t count, uint32_t parts, std::span<const uint32_t> weights);

	public:
		RenderThreadPool(Diligent::IDeviceContext& immediate, std::vector<Diligent::RefCntAutoPtr<Diligent::IDeviceContext>> deferred);
		RenderThreadPool(const RenderThreadPool&) = delete;
		RenderThreadPool(RenderThreadPool&&) = delete;
		RenderThreadPool& operator=(const RenderThreadPool&) = delete;
		RenderThreadPool& operator=(RenderThreadPool&&) = delete;
		~RenderThreadPool();

		bool record(uint32_t count, const rawrbox::RenderThreadPool::RecordFunc& record, const rawrbox::RenderThreadPool::SetupFunc& setup = nullptr, std::span<const uint32_t> weights = {}, uint32_t grain = 1U);
		void finishFrame();

		[[nodiscard]] uint32_t slots() const;
		[[nodiscard]] uint32_t contextCount() const;

		[[nodiscard]] static bool isRecording();
		[[nodiscard]] static Diligent::IDeviceContext* currentContext();
		[[nodiscard]] static uint32_t contextIndex();
	};
} // namespace rawrbox