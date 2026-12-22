#include <rawrbox/engine/engine.hpp>
#include <rawrbox/imgui/manager.hpp>
#include <rawrbox/render/static.hpp>
#include <rawrbox/render/utils/barrier.hpp>
#include <rawrbox/utils/vfs.hpp>

#include <fmt/format.h>

// ---- IMGUI ----
#include <tracy/Tracy.hpp>

#include <backends/imgui_impl_glfw.h>
#include <imgui.h>
// ---------------

#include <cstring>
#include <span>

#ifdef RAWRBOX_IMGUI_IMPLOT
	#include <implot.h>
#endif

#ifdef RAWRBOX_IMGUI_RICHMD
	#include <rawrbox/render/resources/texture.hpp>
	#include <rawrbox/resources/manager.hpp>

	#include <imgui_rich_md/rich_md.h>
	#include <imgui_rich_md/rich_md_host.h>
#endif

namespace rawrbox {
	// PROTECTED ---
	// TEXTURE ----
	std::unordered_map<int, std::unique_ptr<rawrbox::TextureImage>> IMGUIManager::_textures = {};
	// -------

	// FONTS ----
	std::unordered_map<std::string, ImFont*> IMGUIManager::_fonts = {};
	// -------

	std::string IMGUIManager::_init = {};
	// ---------

	void IMGUIManager::renderDrawData(ImDrawData* data) {
		if (rawrbox::RENDERER == nullptr) return;
		if (data == nullptr || data->DisplaySize.x <= 0.0F || data->DisplaySize.y <= 0.0F || data->CmdLists.empty())
			return;

		rawrbox::Stencil* stencil = rawrbox::RENDERER->stencil();

		std::vector<rawrbox::PosUVColorVertexData> vertices = {};
		std::vector<uint32_t> indices = {};
		std::vector<uint32_t> rendered = {};

		for (ImDrawList* pCmdList : data->CmdLists) {
			rendered.assign(static_cast<size_t>(pCmdList->VtxBuffer.Size), 0U);

			for (const ImDrawCmd& pCmd : pCmdList->CmdBuffer) {
				if (pCmd.UserCallback != nullptr) {
					// NOLINTBEGIN(*)
					if (pCmd.UserCallback == ImDrawCallback_ResetRenderState) {
						// NOLINTEND(*)
						continue; // Not supported
					}

					pCmd.UserCallback(pCmdList, &pCmd);
					continue;
				}

				if (pCmd.ElemCount == 0) continue;

				// Apply scissor/clipping rectangle
				rawrbox::AABBu Scissor(
				    static_cast<uint32_t>((pCmd.ClipRect.x - data->DisplayPos.x) * data->FramebufferScale.x),
				    static_cast<uint32_t>((pCmd.ClipRect.y - data->DisplayPos.y) * data->FramebufferScale.y),
				    static_cast<uint32_t>((pCmd.ClipRect.z - data->DisplayPos.x) * data->FramebufferScale.x),
				    static_cast<uint32_t>((pCmd.ClipRect.w - data->DisplayPos.y) * data->FramebufferScale.y));

				if (!Scissor.valid()) continue;

				const rawrbox::TextureBase* texture = pCmd.GetTexID();
				if (texture == nullptr) texture = rawrbox::MISSING_TEXTURE.get();

				const uint32_t textureID = texture->getTextureID();
				const float slice = static_cast<float>(texture->getSlice());

				// Copy changed vertices only ----
				vertices.clear();
				indices.clear();

				const std::span<const ImDrawIdx> used(pCmdList->IdxBuffer.Data + pCmd.IdxOffset, pCmd.ElemCount);

				for (const ImDrawIdx index : used) {
					const size_t source = static_cast<size_t>(pCmd.VtxOffset) + index;
					if (rendered[source] == 0U) {
						rawrbox::PosUVColorVertexData& vertex = vertices.emplace_back();
						std::memcpy(&vertex, &pCmdList->VtxBuffer.Data[source], sizeof(ImDrawVert));

						vertex.textureID = textureID;
						vertex.uv.z = slice;

						rendered[source] = static_cast<uint32_t>(vertices.size());
					}

					indices.push_back(rendered[source] - 1U);
				}

				for (const ImDrawIdx index : used) {
					rendered[static_cast<size_t>(pCmd.VtxOffset) + index] = 0U;
				}
				// ------------

				stencil->pushOptimize(false);
				stencil->pushClipping({Scissor, true});

				stencil->drawVertices(vertices, indices);

				stencil->popClipping();
				stencil->popOptimize();
			}
		}
	}
	//------

	// PROTECTED ---
	void IMGUIManager::init(const rawrbox::IMGUISettings& settings) {
		const rawrbox::Window* window = rawrbox::Window::getWindow();
		const rawrbox::RendererBase& renderer = window->getRenderer();

		// SETUP IMGUI
		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		settings.dark ? ImGui::StyleColorsDark() : ImGui::StyleColorsLight();

#ifdef RAWRBOX_IMGUI_IMPLOT
		ImPlot::CreateContext();
		settings.dark ? ImPlot::StyleColorsDark() : ImPlot::StyleColorsLight();
#endif

		ImGuiIO& IO = ImGui::GetIO();
		IO.BackendRendererName = "RawrBox-IMGUI";

		IO.ConfigFlags |= settings.flags;
		if (settings.docking) IO.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

		IO.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
		IO.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;

		IMGUIManager::_init = settings.ini.has_value() ? settings.ini->generic_string() : std::string();
		IO.IniFilename = settings.ini.has_value() ? IMGUIManager::_init.c_str() : nullptr;

		switch (renderer.getRenderType()) {
			case Diligent::RENDER_DEVICE_TYPE_D3D12:
				ImGui_ImplGlfw_InitForOther(window->getGLFWHandle(), true);
				break;
			case Diligent::RENDER_DEVICE_TYPE_VULKAN:
				ImGui_ImplGlfw_InitForVulkan(window->getGLFWHandle(), true);
				break;
			default:
				throw std::runtime_error("Not supported");
				break;
		}
			// ----

#ifdef RAWRBOX_IMGUI_RICHMD
		RichMd::HostServices services = {};
		services.ReadAsset = [](const std::string& path) -> RichMd::AssetBytes {
			std::vector<uint8_t> data = rawrbox::VFS::read(path);
			if (data.empty()) return RichMd::ReadAssetDefault(path);

			return data;
		};

		RichMd::MarkdownOptions options = {};
		if (settings.onLink != nullptr) {
			options.callbacks.OnOpenLink = [onLink = settings.onLink](const std::string& url) { onLink(url); };
		}

		if (settings.onImage != nullptr) {
			options.callbacks.OnImage = settings.onImage;
		} else {
			options.callbacks.OnImage = [](const std::string& path) -> std::optional<RichMd::MarkdownImage> {
				if (!rawrbox::RESOURCES::isLoaded(path)) {
					const std::string ext = std::filesystem::path(path).extension().generic_string();
					const bool canLoad = std::ranges::any_of(rawrbox::RESOURCES::getLoaders(), [&ext](const auto& loader) {
						return dynamic_cast<rawrbox::TextureLoader*>(loader.get()) != nullptr && loader->canLoad(ext);
					});

					if (!canLoad || !rawrbox::VFS::contains(path)) return RichMd::OnImage_Default(path);
				}

				rawrbox::TextureBase* texture = rawrbox::RESOURCES::loadFile<rawrbox::ResourceTexture>(path)->get();
				const rawrbox::Vector2f size = texture->getSize().cast<float>();

				return RichMd::MarkdownImage{
				    .texture_id = texture,
				    .size = {size.x, size.y},

				    .uv0 = {0.F, 0.F},
				    .uv1 = {1.F, 1.F},

				    .col_tint = {1.F, 1.F, 1.F, 1.F},
				    .col_border = {0.F, 0.F, 0.F, 0.F}};
			};
		}

		RichMd::SetHostServices(services);
		RichMd::CreateContext(options);
#endif
	}

	void IMGUIManager::clear() {
		ZoneScopedN("IMGUIManager::clear");
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();
	}

	void IMGUIManager::render() {
		ZoneScopedN("IMGUIManager::render");
		ImGui::Render();

		ImDrawData* data = ImGui::GetDrawData();

		// Textures ----
		for (ImTextureData* tex : *data->Textures) {
			switch (tex->Status) {
				case ImTextureStatus_WantCreate:
					{
						if (tex->Format != ImTextureFormat_RGBA32) RAWRBOX_CRITICAL("Unsupported IMGUI texture format, only RGBA32 is supported");

						std::unique_ptr<rawrbox::TextureImage> texture = std::make_unique<rawrbox::TextureImage>(rawrbox::Vector2u(tex->Width, tex->Height), static_cast<const uint8_t*>(tex->GetPixels()), uint8_t(4));
						texture->setName("IMGUI");
						texture->upload(Diligent::TEX_FORMAT_UNKNOWN, rawrbox::TextureFlags::DYNAMIC);

						tex->SetTexID(texture.get());
						tex->SetStatus(ImTextureStatus_OK);

						IMGUIManager::_textures[tex->UniqueID] = std::move(texture);
						break;
					}
				case ImTextureStatus_WantUpdates:
					{
						Diligent::ITexture* handle = IMGUIManager::_textures.at(tex->UniqueID)->getTexture();
						Diligent::IDeviceContext* context = rawrbox::RENDERER->context();

						rawrbox::BarrierUtils::barrier({{handle, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::RESOURCE_STATE_COPY_DEST, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE}});
						for (const ImTextureRect& rect : tex->Updates) {
							Diligent::Box UpdateBox;
							UpdateBox.MinX = rect.x;
							UpdateBox.MinY = rect.y;
							UpdateBox.MaxX = rect.x + rect.w;
							UpdateBox.MaxY = rect.y + rect.h;

							Diligent::TextureSubResData SubresData;
							SubresData.Stride = static_cast<uint64_t>(tex->GetPitch());
							SubresData.pData = tex->GetPixelsAt(rect.x, rect.y);

							context->UpdateTexture(handle, 0, 0, UpdateBox, SubresData, Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY, Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);
						}
						rawrbox::BarrierUtils::barrier({{handle, Diligent::RESOURCE_STATE_COPY_DEST, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE}});

						tex->SetStatus(ImTextureStatus_OK);
						break;
					}
				case ImTextureStatus_WantDestroy:
					{
						if (tex->UnusedFrames == 0) break;

						IMGUIManager::_textures.erase(tex->UniqueID);
						tex->SetTexID(ImTextureID_Invalid);
						tex->SetStatus(ImTextureStatus_Destroyed);
						break;
					}
				default:
					break;
			}
		}
		// ------------

		IMGUIManager::renderDrawData(data);
	}

	// FONTS ----
	ImFont* IMGUIManager::loadFont(const std::filesystem::path& path, float size) {
		if (ImGui::GetCurrentContext() == nullptr) RAWRBOX_CRITICAL("IMGUIManager not initialized");

		const std::string key = fmt::format("{}-{}", path.generic_string(), size);
		const std::unordered_map<std::string, ImFont*>::iterator& fnd = IMGUIManager::_fonts.find(key);
		if (fnd != IMGUIManager::_fonts.end()) return fnd->second;

		if (!rawrbox::VFS::contains(path)) return nullptr;

		const std::vector<uint8_t> data = rawrbox::VFS::read(path);
		if (data.empty()) return nullptr;

		ImFontAtlas* fonts = ImGui::GetIO().Fonts;
		if (fonts->Fonts.empty()) fonts->AddFontDefault();

		void* fontData = IM_ALLOC(data.size()); // Thanks i hate it
		std::memcpy(fontData, data.data(), data.size());

		ImFontConfig config = {};
		config.PixelSnapH = true;

		config.OversampleH = 1;
		config.OversampleV = 1;

		ImFont* font = fonts->AddFontFromMemoryTTF(fontData, static_cast<int>(data.size()), size * IMGUIManager::getHeightPerEm(data), &config); // Match rawrbox ui
		IMGUIManager::_fonts[key] = font;

		return font;
	}

	float IMGUIManager::getHeightPerEm(const std::vector<uint8_t>& data) {
		if (data.size() < 12) return 1.F;
		const size_t numTables = (static_cast<size_t>(data[4]) << 8U) | data[5];

		size_t head = 0;
		size_t hhea = 0;

		for (size_t i = 0; i < numTables; i++) {
			const size_t record = 12 + (i * 16);
			if (record + 16 > data.size()) break;

			const std::string tag(data.begin() + static_cast<std::ptrdiff_t>(record), data.begin() + static_cast<std::ptrdiff_t>(record + 4));
			const size_t offset = (static_cast<size_t>(data[record + 8]) << 24U) | (static_cast<size_t>(data[record + 9]) << 16U) | (static_cast<size_t>(data[record + 10]) << 8U) | data[record + 11];

			if (tag == "head") head = offset;
			if (tag == "hhea") hhea = offset;
		}

		if (head == 0 || hhea == 0 || head + 20 > data.size() || hhea + 8 > data.size()) return 1.F;

		const uint16_t em = static_cast<uint16_t>((data[head + 18] << 8U) | data[head + 19]);

		const int16_t ascent = static_cast<int16_t>((data[hhea + 4] << 8U) | data[hhea + 5]);
		const int16_t descent = static_cast<int16_t>((data[hhea + 6] << 8U) | data[hhea + 7]);

		if (em == 0) return 1.F;
		return static_cast<float>(ascent - descent) / static_cast<float>(em);
	}
	// -------

	void IMGUIManager::shutdown(rawrbox::ENGINE_THREADS thread) {
		if (thread == rawrbox::ENGINE_THREADS::THREAD_RENDER) {
#ifdef RAWRBOX_IMGUI_RICHMD
			RichMd::DestroyContext();
#endif

			for (ImTextureData* tex : ImGui::GetPlatformIO().Textures) {
				tex->SetTexID(ImTextureID_Invalid);
				tex->SetStatus(ImTextureStatus_Destroyed);
			}

			IMGUIManager::_fonts.clear();
			IMGUIManager::_textures.clear();
		} else {
			ImGui_ImplGlfw_Shutdown();
#ifdef RAWRBOX_IMGUI_IMPLOT
			ImPlot::DestroyContext();
#endif
			ImGui::DestroyContext();
		}
	}
	//------
} // namespace rawrbox