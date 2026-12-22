#include <rawrbox/engine/static.hpp>
#include <rawrbox/math/utils/color.hpp>
#include <rawrbox/render/bindless.hpp>
#include <rawrbox/render/static.hpp>
#include <rawrbox/render/textures/base.hpp>
#include <rawrbox/render/textures/utils/utils.hpp>
#include <rawrbox/render/utils/pipeline.hpp>

#include <GraphicsAccessories.hpp>
#include <tracy/Tracy.hpp>

#include <fmt/format.h>

#include <bit>

namespace rawrbox {
	// IMAGE DATA ---
	bool ImageData::transparent() const {
		if (this->encoded()) return this->channels == 4U;
		if (this->channels != 4U || this->frames.empty()) return false;

		for (const rawrbox::ImageFrame& frame : this->frames) {
			for (size_t o = 0; o + 3 < frame.pixels.size(); o += this->channels) {
				if (frame.pixels[o + 3] != 255U) return true;
			}
		}

		return false;
	}
	// ----

	TextureBase::~TextureBase() {
		rawrbox::BindlessManager::unregisterUpdateTexture(*this);
		if (this->_failedToLoad) return; // Don't delete the fallback

		rawrbox::BindlessManager::unregisterTexture(*this);
		this->_textureID = 0; // Back to MISSING

		RAWRBOX_DESTROY(this->_tex);
		this->_tex = nullptr;

		RAWRBOX_DESTROY(this->_handle);
		this->_handle = nullptr;
	}

	void TextureBase::loadFallback() {
		this->_failedToLoad = true;

		const std::shared_ptr<rawrbox::TextureMissing> missing = this->_type == rawrbox::TEXTURE_TYPE::VERTEX ? rawrbox::MISSING_VERTEX_TEXTURE : rawrbox::MISSING_TEXTURE;

		this->_data.frames = missing->getData().frames;
		this->_handle = missing->getHandle();
		this->_textureID = missing->getTextureID();
	}

	void TextureBase::updateSampler() {
		if (this->_handle == nullptr) return;
		this->_handle->SetSampler(this->getSampler());
	}

	void TextureBase::rebuild() {
		if (this->_tex == nullptr) return;

		Diligent::TextureDesc desc = this->_tex->GetDesc();
		if (this->_data.encoded()) RAWRBOX_CRITICAL("Cannot rebuild pre-encoded texture '{}'", this->_name);

		// NOLINTBEGIN(cppcoreguidelines-pro-type-union-access)
		if (desc.ArraySize != this->_data.total()) RAWRBOX_CRITICAL("Cannot rebuild texture '{}', slice count {} does not match image data {}", this->_name, desc.ArraySize, this->_data.total());
		// NOLINTEND(cppcoreguidelines-pro-type-union-access)

		desc.Width = this->_data.size.x;
		desc.Height = this->_data.size.y;
		desc.MipLevels = desc.MipLevels > 1U ? static_cast<uint32_t>(std::bit_width(std::max(desc.Width, desc.Height))) : 1U;
		desc.Name = this->_name.c_str();

		std::vector<std::vector<uint8_t>> generated = {};
		std::vector<Diligent::TextureSubResData> subresData = this->getSubresources(desc, generated);

		Diligent::TextureData data;
		data.pSubResources = subresData.data();
		data.NumSubresources = static_cast<uint32_t>(subresData.size());

		Diligent::RefCntAutoPtr<Diligent::ITexture> texture;
		rawrbox::RENDERER->device()->CreateTexture(desc, &data, &texture);
		if (texture == nullptr) RAWRBOX_CRITICAL("Failed to rebuild texture '{}'", this->_name);

		rawrbox::BarrierUtils::barrier({{texture, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE}});

		this->_tex = texture;
		this->_handle = this->_tex->GetDefaultView(Diligent::TEXTURE_VIEW_SHADER_RESOURCE);

		this->updateSampler();
		if (this->_registered) rawrbox::BindlessManager::updateTextureHandle(*this);
	}

	void TextureBase::tryGetFormatChannels(Diligent::TEXTURE_FORMAT& format, uint8_t& channels) {
		if (format == Diligent::TEXTURE_FORMAT::TEX_FORMAT_UNKNOWN) {
			switch (channels) {
				case 1:
					format = Diligent::TEXTURE_FORMAT::TEX_FORMAT_A8_UNORM;
					break;
				case 2:
					format = Diligent::TEXTURE_FORMAT::TEX_FORMAT_RG8_UNORM;
					break;
				default:
				case 3:
				case 4:
					format = this->_sRGB ? Diligent::TEXTURE_FORMAT::TEX_FORMAT_RGBA8_UNORM_SRGB : Diligent::TEXTURE_FORMAT::TEX_FORMAT_RGBA8_UNORM;
					break;
			}
		}

		if (channels == 0U) {
			switch (format) {
				case Diligent::TEXTURE_FORMAT::TEX_FORMAT_A8_UNORM:
				case Diligent::TEXTURE_FORMAT::TEX_FORMAT_R8_UNORM:
					channels = 1U;
					break;
				case Diligent::TEXTURE_FORMAT::TEX_FORMAT_RG8_UNORM:
					channels = 2U;
					break;
				case Diligent::TEXTURE_FORMAT::TEX_FORMAT_RGBA8_UNORM:
				case Diligent::TEXTURE_FORMAT::TEX_FORMAT_RGBA8_UNORM_SRGB:
				default:
					channels = 4U;
					break;
			}
		}

		// No RGB8, replace with SRGB
		if (this->_data.channels == 3U) {
			this->_data.channels = 4U;

			std::vector<uint8_t>& pixels = this->_data.pixels();
			if (!pixels.empty()) {
				pixels = rawrbox::ColorUtils::setChannels(3U, 4U, this->_data.size.x, this->_data.size.y, pixels);
			}
		}
	}

	// UTILS ---
	void TextureBase::setID(uint64_t id) { this->_id = id; }
	uint64_t TextureBase::getID() const { return this->_id; }

	const rawrbox::ImageData& TextureBase::getData() const { return this->_data; }
	const std::vector<uint8_t>& TextureBase::getPixels(size_t index) const {
		if (index > this->_data.frames.size()) RAWRBOX_CRITICAL("Pixel data from frame index {} not found", index);
		if (this->_data.encoded()) RAWRBOX_CRITICAL("Texture '{}' is GPU encoded into 'KTX2'! Raw pixels are not available", this->_name);

		return this->_data.frames[index].pixels;
	}

	bool TextureBase::hasTransparency() const { return this->_data.channels == 4U && this->_transparent; }
	const rawrbox::Vector2u& TextureBase::getSize() const { return this->_data.size; }

	uint8_t TextureBase::getChannels() const { return this->_data.channels; }

	bool TextureBase::isValid() const {
		return this->getHandle() != nullptr && (this->_failedToLoad || this->_textureID != 0);
	}

	bool TextureBase::isRegistered() const { return this->_registered; }

	uint32_t TextureBase::getDepthTextureID() const { return this->_depthTextureID; }
	uint32_t TextureBase::getTextureID() const { return this->_textureID; }
	void TextureBase::setDepthTextureID(uint32_t id) { this->_depthTextureID = id; }
	void TextureBase::setTextureID(uint32_t id) {
		this->_textureID = id;
		this->_registered = true;
	}

	Diligent::ITexture* TextureBase::getTexture() const { return this->_tex; }
	Diligent::ITextureView* TextureBase::getHandle() const { return this->_handle; }

	Diligent::ISampler* TextureBase::getSampler() {
		return this->_sampler == nullptr ? rawrbox::PipelineUtils::defaultSampler : this->_sampler;
	}
	void TextureBase::setSampler(Diligent::SamplerDesc desc) {
		uint32_t id = desc.AddressU << 6 | desc.AddressV << 3 | desc.AddressW;
		this->_sampler = rawrbox::PipelineUtils::registerSampler(id, desc);

		this->updateSampler();
	}

	void TextureBase::setType(rawrbox::TEXTURE_TYPE type) { this->_type = type; }
	rawrbox::TEXTURE_TYPE TextureBase::getType() const { return this->_type; }

	const std::string& TextureBase::getName() const { return this->_name; }
	void TextureBase::setName(const std::string& name) { this->_name = fmt::format("RawrBox::Texture::{}", name); }

	void TextureBase::setSRGB(bool set) { this->_sRGB = set; }

	void TextureBase::setColorData(bool color) { this->_colorData = color; }

	void TextureBase::setSlice(uint32_t id) { this->_slice = id; }
	uint32_t TextureBase::getSlice() const { return this->_slice; }
	// ----

	void TextureBase::upload(Diligent::TEXTURE_FORMAT format, uint32_t flags) {
		if (this->_failedToLoad || this->_handle != nullptr) return; // Failed texture is already bound, so skip it
		ZoneScopedN("TextureBase::upload");
		ZoneText(this->_name.c_str(), this->_name.size());

		if (!this->_data.valid()) RAWRBOX_CRITICAL("Cannot upload invalid image data");
		if (this->_data.total() > 2048U) RAWRBOX_CRITICAL("Cannot upload more than 2048 image frames");

		// Try to determine texture format
		if (this->_data.encoded()) {
			format = this->_data.format;
		} else {
			this->tryGetFormatChannels(format, this->_data.channels);
		}
		// --------------------------------

		if (this->_data.empty()) {
			this->_data.createFrame();
		} else {
			this->_transparent = this->_data.transparent();
		}

		const bool dynamic = (flags & rawrbox::TextureFlags::DYNAMIC) != 0U;

		Diligent::TextureDesc desc;
		desc.Type = Diligent::RESOURCE_DIM_TEX_2D_ARRAY;
		desc.BindFlags = Diligent::BIND_SHADER_RESOURCE;
		desc.Usage = dynamic ? Diligent::USAGE_DEFAULT : Diligent::USAGE_IMMUTABLE;
		desc.CPUAccessFlags = Diligent::CPU_ACCESS_NONE;
		desc.Width = this->_data.size.x;
		desc.Height = this->_data.size.y;
		desc.Format = format;
		desc.Name = this->_name.c_str();

		// Mips ---
		desc.MipLevels = 1;
		if (!this->_data.frames.front().mips.empty()) {
			desc.MipLevels = static_cast<uint32_t>(this->_data.frames.front().mips.size()) + 1U;
		} else if (!dynamic && (flags & rawrbox::TextureFlags::NO_MIPMAPS) == 0U && !this->_data.encoded()) {
			desc.MipLevels = static_cast<uint32_t>(std::bit_width(std::max(desc.Width, desc.Height)));
		}
		// ----

		// NOLINTBEGIN(cppcoreguidelines-pro-type-union-access)
		desc.ArraySize = static_cast<uint32_t>(this->_data.total());
		// NOLINTEND(cppcoreguidelines-pro-type-union-access)

		std::vector<std::vector<uint8_t>> generated = {};
		std::vector<Diligent::TextureSubResData> subresData = this->getSubresources(desc, generated);

		Diligent::TextureData data;
		data.pSubResources = subresData.data();
		data.NumSubresources = static_cast<uint32_t>(subresData.size());

		rawrbox::RENDERER->device()->CreateTexture(desc, &data, &this->_tex);
		if (this->_tex == nullptr) RAWRBOX_CRITICAL("Failed to create texture '{}'", this->_name);

		// Get handles --
		this->_handle = this->_tex->GetDefaultView(Diligent::TEXTURE_VIEW_SHADER_RESOURCE);
		// -------

		rawrbox::runOnRenderThread([this]() {
			rawrbox::BarrierUtils::barrier({{this->_tex, Diligent::RESOURCE_STATE_UNKNOWN, Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE}});
			rawrbox::BindlessManager::registerTexture(*this);
		});
	}

	std::vector<Diligent::TextureSubResData> TextureBase::getSubresources(const Diligent::TextureDesc& desc, std::vector<std::vector<uint8_t>>& generated) const {
		// NOLINTBEGIN(cppcoreguidelines-pro-type-union-access)
		const uint32_t slices = desc.ArraySize;
		// NOLINTEND(cppcoreguidelines-pro-type-union-access)

		const bool generate = desc.MipLevels > 1U && !this->_data.encoded() && this->_data.frames.front().mips.empty();
		const bool color = this->_colorData && this->_type == rawrbox::TEXTURE_TYPE::PIXEL;

		if (generate)
			generated.reserve(static_cast<size_t>(slices) * (desc.MipLevels - 1U));

		std::vector<Diligent::TextureSubResData> subres(static_cast<size_t>(slices) * desc.MipLevels);
		for (uint32_t slice = 0; slice < slices; slice++) {
			const rawrbox::ImageFrame& frame = this->_data.frames[slice];
			const std::vector<uint8_t>* level = &frame.pixels;
			rawrbox::Vector2u size = this->_data.size;

			for (uint32_t mip = 0; mip < desc.MipLevels; mip++) {
				if (mip > 0U) {
					level = generate ? &generated.emplace_back(rawrbox::TextureUtils::downsample(*level, size, this->_data.channels, color)) : &frame.mips[mip - 1U];
					size = {std::max(size.x / 2U, 1U), std::max(size.y / 2U, 1U)};
				}

				Diligent::TextureSubResData& res = subres[static_cast<size_t>(slice) * desc.MipLevels + mip];
				res.pData = level->data();
				res.Stride = Diligent::GetMipLevelProperties(desc, mip).RowSize;
			}
		}

		return subres;
	}

	void TextureBase::resize(const rawrbox::Vector2u& size) {
		if (this->_failedToLoad || this->_tex == nullptr) return;
		if (size.x == 0U || size.y == 0U) RAWRBOX_CRITICAL("Invalid texture size {}x{} for '{}'", size.x, size.y, this->_name);
		if (size == this->_data.size) return;
		if (this->_data.encoded()) RAWRBOX_CRITICAL("Cannot resize pre-encoded texture '{}'", this->_name);

		const size_t pixelCount = static_cast<size_t>(size.x) * size.y * this->_data.channels;
		const bool hasSize = this->_data.size.x != 0U && this->_data.size.y != 0U;

		// Neighbour pixel resize
		for (rawrbox::ImageFrame& frame : this->_data.frames) {
			if (!hasSize || frame.pixels.empty()) {
				frame.pixels.assign(pixelCount, 0U);
			} else {
				frame.pixels = rawrbox::TextureUtils::resize(this->_data.size, frame.pixels, size, this->_data.channels);
			}
		}

		this->_data.size = size;
		rawrbox::runOnRenderThread([this]() { this->rebuild(); });
	}

	void TextureBase::update() {}
	bool TextureBase::requiresUpdate() const { return false; }

} // namespace rawrbox