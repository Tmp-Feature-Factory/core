#include "chime_player.hpp"

#include "helix/tones.hpp"

#include "miniaudio.h"

#include <chrono>
#include <cstdio>
#include <vector>

namespace helix {

ChimePlayer::ChimePlayer() : worker_([this] { run(); }) {}

ChimePlayer::~ChimePlayer() {
  {
    const std::lock_guard<std::mutex> guard(mutex_);
    quit_ = true;
  }
  wake_.notify_one();
  worker_.join();
}

void ChimePlayer::play(TimerPhase block) {
  {
    const std::lock_guard<std::mutex> guard(mutex_);
    requested_ = block;
  }
  wake_.notify_one();
}

void ChimePlayer::run() {
  bool reported = false;
  while (true) {
    TimerPhase block;
    {
      std::unique_lock<std::mutex> guard(mutex_);
      wake_.wait(guard, [this] { return quit_ || requested_; });
      if (quit_) return;
      block = *requested_;
      requested_.reset();
    }
    if (!playNow(block) && !reported) {
      std::fprintf(stderr, "helix: audio unavailable, completion sounds are silent\n");
      reported = true;
    }
  }
}

bool ChimePlayer::playNow(TimerPhase block) {
  ma_engine engine;
  if (ma_engine_init(nullptr, &engine) != MA_SUCCESS) return false;

  const int sampleRate = static_cast<int>(ma_engine_get_sample_rate(&engine));
  const std::vector<float> samples = completionTone(block, sampleRate);

  bool played = false;
  ma_audio_buffer buffer;
  auto bufferConfig = ma_audio_buffer_config_init(ma_format_f32, 1, samples.size(), samples.data(), nullptr);
  bufferConfig.sampleRate = static_cast<ma_uint32>(sampleRate);
  if (ma_audio_buffer_init(&bufferConfig, &buffer) == MA_SUCCESS) {
    ma_sound sound;
    if (ma_sound_init_from_data_source(&engine, &buffer, MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, &sound) ==
        MA_SUCCESS) {
      played = ma_sound_start(&sound) == MA_SUCCESS;
      if (played) {
        // Tone length, plus time for the device to play what it has buffered.
        const auto length = std::chrono::milliseconds(samples.size() * 1000 / static_cast<std::size_t>(sampleRate) + 300);
        std::unique_lock<std::mutex> guard(mutex_);
        wake_.wait_for(guard, length, [this] { return quit_; });
      }
      ma_sound_uninit(&sound);
    }
    ma_audio_buffer_uninit(&buffer);
  }
  ma_engine_uninit(&engine);
  return played;
}

} // namespace helix
