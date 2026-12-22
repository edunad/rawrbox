#include <rawrbox/bass/bass_config.hpp>
#include <rawrbox/bass/manager.hpp>
#include <rawrbox/bass/sound/instance.hpp>
#include <rawrbox/bass/utils/bass.hpp>
#include <rawrbox/engine/static.hpp>
#include <rawrbox/utils/vfs.hpp>

#include <bass.h>
#include <bass_fx.h>
#include <fmt/printf.h>
#include <tracy/Tracy.hpp>

#include <filesystem>

namespace rawrbox {
	// LOGGER ------
	std::unique_ptr<rawrbox::Logger> BASS::_logger = std::make_unique<rawrbox::Logger>("RawrBox-BASS");
	// -------------

	// STATIC VARS ----
	bool BASS::_initialized = false;
	bool BASS::_shutdown = false;
	bool BASS::_muteOnUnfocus = true;
	float BASS::_masterVolume = 1.F;
	rawrbox::Vector3f BASS::_oldLocation = {};

	// PUBLIC
	std::unordered_map<std::string, std::unique_ptr<rawrbox::SoundBase>> BASS::sounds = {};

	rawrbox::EventNamed<std::pair<uint32_t, double>> BASS::onBEAT;
	rawrbox::EventNamed<std::pair<uint32_t, float>> BASS::onBPM;
	rawrbox::EventNamed<uint32_t> BASS::onSoundEnd;
	// ------------

	// BASS CALLBACKS (Not thread safe! We need to run these on the main thread) ------
	void CALLBACK onHTTPSoundFree(HSYNC /*handle*/, DWORD channel, DWORD /*data*/, void* /*user*/) {
		if (rawrbox::BASS::_shutdown) return;

		rawrbox::runOnRenderThread([channel]() {
			for (auto it = rawrbox::BASS::sounds.begin(); it != rawrbox::BASS::sounds.end();) {
				if (it->second != nullptr && it->second->getSample() == channel) {
					it = rawrbox::BASS::sounds.erase(it);
					continue;
				}
				++it;
			}
		});
	}

	void CALLBACK soundBEAT(uint32_t channel, double beatpos, void* /*user*/) {
		if (rawrbox::BASS::_shutdown) return;

		rawrbox::runOnRenderThread([channel, beatpos]() {
			rawrbox::BASS::onBEAT({channel, beatpos});
		});
	}

	void CALLBACK soundBPM(uint32_t channel, float bpm, void* /*user*/) {
		if (rawrbox::BASS::_shutdown) return;

		rawrbox::runOnRenderThread([channel, bpm]() {
			rawrbox::BASS::onBPM({channel, bpm});
		});
	}

	void CALLBACK soundEnd(HSYNC /*handle*/, DWORD channel, DWORD /*data*/, void* /*user*/) {
		if (rawrbox::BASS::_shutdown) return;

		rawrbox::runOnRenderThread([channel]() {
			rawrbox::BASS::onSoundEnd(static_cast<uint32_t>(channel));
		});
	}
	// ----------------

	// BASS FILE STREAM SUPPORT ------
	struct BASSFileStream {
		std::unique_ptr<rawrbox::VFSStream> stream = nullptr;
		uint64_t position = 0;
	};

	void CALLBACK streamClose(void* user) {
		std::unique_ptr<rawrbox::BASSFileStream> file(static_cast<rawrbox::BASSFileStream*>(user));
	}

	QWORD CALLBACK streamLength(void* user) {
		return static_cast<rawrbox::BASSFileStream*>(user)->stream->size();
	}

	DWORD CALLBACK streamRead(void* buffer, DWORD length, void* user) {
		rawrbox::BASSFileStream* file = static_cast<rawrbox::BASSFileStream*>(user);

		const size_t read = file->stream->read(file->position, static_cast<uint8_t*>(buffer), length);
		file->position += read;

		return static_cast<DWORD>(read);
	}

	BOOL CALLBACK streamSeek(QWORD offset, void* user) {
		rawrbox::BASSFileStream* file = static_cast<rawrbox::BASSFileStream*>(user);
		if (offset > file->stream->size()) return FALSE;

		file->position = offset;
		return TRUE;
	}

	constexpr BASS_FILEPROCS STREAM_PROCS = {
        .close = &streamClose,
        .length = &streamLength,
        .read = &streamRead,
        .seek = &streamSeek
	};
	// ----------------

	void BASS::initialize() {
		uint16_t fxVersion = HIWORD(BASS_FX_GetVersion());
		if (fxVersion != BASSVERSION) RAWRBOX_CRITICAL("BASS Version missmatch! FX [{}] | BASS [{}]", fxVersion, BASSVERSION);

		BASS::_initialized = (BASS_Init(-1, 44100, BASS_DEVICE_3D, nullptr, nullptr) != 0);
		if (BASS::_initialized) {
			BASS::_logger->info("Initialized BASS [{}] and BASS_FX [{}]", fxVersion, BASSVERSION);

			BASS_Start();
			BASS_Set3DFactors(1.0F, 10.0F, 1.0F);
			BASS_Apply3D();
		} else {
			RAWRBOX_CRITICAL("BASS initialize error: {}", BASS_ErrorGetCode());
		}
	}

	void BASS::shutdown() {
		if (!BASS::_initialized || BASS::_shutdown) return;
		BASS::_shutdown = true;

		BASS::sounds.clear();
		BASS_Free();

		BASS::_initialized = false;

		BASS::_logger->warn("BASS Shutdown");
		BASS::_logger.reset();
	}

	// LOAD ----
	rawrbox::SoundBase* BASS::loadSound(const std::filesystem::path& path, uint32_t flags) {
		std::string pth = path.generic_string();

		if (BASS::sounds.find(pth) != BASS::sounds.end()) return BASS::sounds[pth].get();
		ZoneScopedN("BASS::loadSound");
		ZoneText(pth.c_str(), pth.size());

		std::unique_ptr<rawrbox::VFSStream> stream = rawrbox::VFS::open(path);
		if (stream == nullptr) RAWRBOX_CRITICAL("File '{}' not found!", pth);

		const uint64_t size = stream->size();
		if (path.generic_string().rfind(".3D") != std::string::npos) flags |= SoundFlags::SOUND_3D;

		const bool is3D = (flags & SoundFlags::SOUND_3D) > 0;
		const bool beatDetection = (flags & SoundFlags::BEAT_DETECTION) > 0;
		const bool bpmDetection = (flags & SoundFlags::BPM_DETECTION) > 0;
		bool shouldStream = size > RB_BASS_MAX_LOCAL_SIZE;

		HSAMPLE sample = 0;
		const int bassFlags = is3D ? BASS_SAMPLE_3D | BASS_SAMPLE_MONO | BASS_SAMPLE_OVER_DIST | BASS_SAMPLE_MUTEMAX : BASS_SAMPLE_OVER_POS;

		if (shouldStream) {
			std::unique_ptr<rawrbox::BASSFileStream> file = std::make_unique<rawrbox::BASSFileStream>();
			file->stream = std::move(stream);

			sample = BASS_StreamCreateFileUser(STREAMFILE_NOBUFFER, bassFlags, &STREAM_PROCS, file.release());
		} else {
			std::vector<uint8_t> data(size);
			if (stream->read(0, data.data(), data.size()) != data.size()) RAWRBOX_CRITICAL("Failed to read '{}'", pth);

			sample = BASS_SampleLoad(TRUE, data.data(), 0, static_cast<DWORD>(data.size()), RB_BASS_MAX_SOUND_INSTANCES, bassFlags);
		}

		if (sample == 0) rawrbox::BASSUtils::checkBASSError();
		BASS_ChannelSetSync(sample, BASS_SYNC_END, 0, &soundEnd, nullptr);

		if (beatDetection) {
			BASS_FX_BPM_BeatCallbackReset(sample);
			BASS_FX_BPM_BeatCallbackSet(sample, std::bit_cast<BPMBEATPROC*>(&soundBEAT), nullptr);
		}

		if (bpmDetection) {
			BASS_FX_BPM_CallbackReset(sample);
			BASS_FX_BPM_CallbackSet(sample, std::bit_cast<BPMPROC*>(&soundBPM), 1, 0, 0, nullptr);
		}

		BASS::sounds[pth] = std::make_unique<rawrbox::SoundBase>(sample, 0, flags, shouldStream);
		return BASS::sounds[pth].get();
	}

	rawrbox::SoundBase* BASS::loadHTTPSound(const std::string& url, uint32_t flags) {
		if (!url.starts_with("http://") && !url.starts_with("https://")) RAWRBOX_CRITICAL("Invalid sound url '{}'", url);
		if (BASS::sounds.find(url) != BASS::sounds.end()) return BASS::sounds[url].get();
		ZoneScopedN("BASS::loadHTTPSound");
		ZoneText(url.c_str(), url.size());

		if (url.rfind(".3D") != std::string::npos) flags |= SoundFlags::SOUND_3D;

		bool is3D = (flags & SoundFlags::SOUND_3D) > 0;
		bool beatDetection = (flags & SoundFlags::BEAT_DETECTION) > 0;
		bool bpmDetection = (flags & SoundFlags::BPM_DETECTION) > 0;
		bool noBlock = (flags & SoundFlags::NO_BLOCK) > 0;

		int bassFlags = BASS_SAMPLE_LOOP;
		if (noBlock) bassFlags |= BASS_STREAM_BLOCK | BASS_STREAM_AUTOFREE;
		if (is3D) bassFlags |= BASS_SAMPLE_3D | BASS_SAMPLE_MONO | BASS_SAMPLE_OVER_DIST | BASS_SAMPLE_MUTEMAX;

		HSAMPLE sampleStreamed = BASS_StreamCreateURL(url.c_str(), 0, bassFlags, nullptr, nullptr);
		if (sampleStreamed == 0) rawrbox::BASSUtils::checkBASSError();

		BASS_ChannelSetSync(sampleStreamed, BASS_SYNC_END, 0, &soundEnd, nullptr);
		BASS_ChannelSetSync(sampleStreamed, BASS_SYNC_MIXTIME | BASS_SYNC_FREE, 0, &onHTTPSoundFree, nullptr); // Auto cleanup on free

		if (beatDetection) {
			BASS_FX_BPM_BeatCallbackReset(sampleStreamed);
			BASS_FX_BPM_BeatCallbackSet(sampleStreamed, std::bit_cast<BPMBEATPROC*>(&soundBEAT), nullptr);
		}

		if (bpmDetection) {
			BASS_FX_BPM_CallbackReset(sampleStreamed);
			BASS_FX_BPM_CallbackSet(sampleStreamed, std::bit_cast<BPMPROC*>(&soundBPM), 1, 0, 0, nullptr);
		}

		BASS::sounds[url] = std::make_unique<rawrbox::SoundBase>(sampleStreamed, 0, flags, true);
		return BASS::sounds[url].get();
	}
	// ----

	// UTILS -----
	void BASS::setHasFocus(bool focus) {
		if (!BASS::_initialized) return;
		BASS::setMasterVolume(BASS::_muteOnUnfocus ? (focus ? BASS::_masterVolume : 0.F) : BASS::_masterVolume, false); // Mute on unfocus
	}

	void BASS::setMasterVolume(float volume, bool set) {
		volume = std::clamp(volume, 0.F, 1.F);
		if (set) BASS::_masterVolume = volume;

		BASS_SetConfig(BASS_CONFIG_GVOL_MUSIC, static_cast<DWORD>(volume * 10000));
		BASS_SetConfig(BASS_CONFIG_GVOL_SAMPLE, static_cast<DWORD>(volume * 10000));
		BASS_SetConfig(BASS_CONFIG_GVOL_STREAM, static_cast<DWORD>(volume * 10000));
	}

	void BASS::setMuteOnUnfocus(bool set) {
		BASS::_muteOnUnfocus = set;
	}

	float BASS::getMasterVolume() {
		return BASS::_masterVolume;
	}

	void BASS::setListenerLocation(const rawrbox::Vector3f& location, const rawrbox::Vector3f& front, const rawrbox::Vector3f& up) {
		if (!BASS::_initialized) return;

		rawrbox::Vector3f velo = location - BASS::_oldLocation;
		BASS::_oldLocation = location;

		BASS_3DVECTOR Bass_Player = {location.x, location.y, location.z};
		BASS_3DVECTOR Bass_Front = {front.x, front.y, front.z};
		BASS_3DVECTOR Bass_Top = {up.x, up.y, up.z};
		BASS_3DVECTOR Bass_Velocity = {velo.x, velo.y, velo.z};

		BASS_Set3DPosition(&Bass_Player, &Bass_Velocity, &Bass_Front, &Bass_Top);
		BASS_Apply3D();
	}

} // namespace rawrbox