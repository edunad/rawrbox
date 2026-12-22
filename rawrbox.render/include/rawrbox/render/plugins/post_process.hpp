#pragma once

#include <rawrbox/render/plugins/base.hpp>
#include <rawrbox/render/post_process/base.hpp>
#include <rawrbox/render/textures/render.hpp>

namespace rawrbox {
	class PostProcessPlugin : public rawrbox::RenderPlugin {
	protected:
		// BUFFERS ---
		Diligent::RefCntAutoPtr<Diligent::IBuffer> _buffer;
		// -------

		std::unique_ptr<rawrbox::TextureRender> _swapTexture;

		std::vector<std::unique_ptr<rawrbox::PostProcessBase>> _postProcesses = {};

	public:
		PostProcessPlugin() = default;
		PostProcessPlugin(const PostProcessPlugin&) = delete;
		PostProcessPlugin(PostProcessPlugin&&) = delete;
		PostProcessPlugin& operator=(const PostProcessPlugin&) = delete;
		PostProcessPlugin& operator=(PostProcessPlugin&&) = delete;
		~PostProcessPlugin() override;

		void initialize(const rawrbox::Vector2u& size) override;
		void upload() override;

		void signatures(std::vector<Diligent::PipelineResourceDesc>& sig) override;
		void bindStatic(Diligent::IPipelineResourceSignature& sig) override;
		void postRender(const rawrbox::CameraBase& camera) override;
		void resizeCamera(const rawrbox::CameraBase& camera) override;

		// PLUGIN UTILS ----
		template <class T = rawrbox::PostProcessBase, typename... CallbackArgs>
			requires(std::derived_from<T, rawrbox::PostProcessBase>)
		T* add(CallbackArgs&&... args) {
			std::unique_ptr<T> process = std::make_unique<T>(std::forward<CallbackArgs>(args)...);

			T* pro = process.get();
			this->_postProcesses.push_back(std::move(process));
			return pro;
		}

		virtual void remove(size_t indx);
		// ----

		// UTILS ----=
		[[nodiscard]] virtual rawrbox::PostProcessBase* get(size_t indx) const;
		[[nodiscard]] virtual Diligent::IBuffer* getBuffer() const;
		[[nodiscard]] virtual size_t count() const;
		// ---------

		[[nodiscard]] short getPriority() const override;
		std::string getID() override;
	};
} // namespace rawrbox