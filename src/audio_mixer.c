/* Copyright (C) 2019 Nunuhara Cabbage <nunuhara@haniwa.technology>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://gnu.org/licenses/>.
 */

#include <stdatomic.h>
#include <math.h>
#include <assert.h>

#include <sndfile.h>
#include <SDL.h>

#include "system4.h"
#include "system4/archive.h"
#include "system4/ex.h"
#include "system4/utfsjis.h"

#include "audio.h"
#include "mixer.h"
#include "xsystem4.h"

#define clamp(min_value, max_value, value) min(max_value, max(min_value, value))
#define muldiv(x, y, denom) ((int64_t)(x) * (int64_t)(y) / (int64_t)(denom))

#ifndef M_PI
#define M_PI (3.14159265358979323846)
#endif

/*
 * The actual mixer implementation is contained in this header.
 * The rest of this file implements a high level interface for managing mixer
 * channels (loading audio, starting/stopping, etc.)
 */
#define STS_MIXER_IMPLEMENTATION
#include "sts_mixer.h"

#define CHUNK_SIZE 1024

struct fade {
	atomic_bool fading;
	bool stop;
	uint_least32_t start_pos;
	uint_least32_t frames;
	uint_least32_t elapsed;
	float start_volume;
	float end_volume;
	enum fade_curve curve;
};

struct channel {
	// archive data
	struct archive_data *dfile;
	int mixer_no;

	// audio file data
	SNDFILE *file;
	SF_INFO info;
	sf_count_t offset;

	// stream data
	atomic_int voice;
	sts_mixer_stream_t stream;
	float data[CHUNK_SIZE * 2];

	// main thread read-only
	atomic_uint_least32_t frame;

	atomic_uint volume;
	atomic_bool swapped;
	uint_least32_t loop_start;
	uint_least32_t loop_end;
	atomic_uint loop_count;
	struct fade fade;
};

struct mixer {
	sts_mixer_t mixer;
	sts_mixer_stream_t stream;
	int voice;
	atomic_bool muted;
	int default_volume;
	float data[CHUNK_SIZE * 2];
	char *name;

	struct mixer *parent;
	struct mixer **children;
	int nr_children;
};

static struct mixer *master = NULL;
static struct mixer *mixers = NULL;
static int nr_mixers = 0;
static int nr_public_mixers = 0;

static SDL_AudioDeviceID audio_device = 0;

/*
 * The SDL2 audio callback.
 */
static void audio_callback(possibly_unused void *data, Uint8 *stream, int len)
{
	sts_mixer_mix_audio(&master->mixer, stream, len / (sizeof(float) * 2));
	if (master->muted) {
		memset(stream, 0, len);
	}
}

/*
 * Seek to the specified position in the stream.
 * Returns true if the seek succeeded, otherwise returns false.
 */
static bool cb_seek(struct channel *ch, uint_least32_t pos)
{
	if (pos > ch->info.frames) {
		pos = ch->info.frames;
	}
	sf_count_t r = sf_seek(ch->file, pos, SEEK_SET);
	if (r < 0) {
		WARNING("sf_seek failed");
		return false;
	}
	ch->frame = r;
	return true;
}

/*
 * Seek to loop start, if the stream should loop.
 * Returns true if the stream should loop, false if it should stop.
 */
static bool cb_loop(struct channel *ch)
{
	if (!cb_seek(ch, ch->loop_start) || ch->loop_count == 1) {
		return false;
	}
	if (ch->loop_count > 1) {
		ch->loop_count--;
	}
	return true;
}

/*
 * Callback to refill the stream's audio data.
 * Called from sys_mixer_mix_audio.
 */
static int cb_read_frames(struct channel *ch, float *out, sf_count_t frame_count, uint_least32_t *num_read)
{
	*num_read = 0;

	// handle case where chunk crosses loop point (seamless)
	// NOTE: it's assumed that the length of the loop is greater than the chunk length
	if (ch->frame + frame_count >= ch->loop_end) {
		// read frames up to loop_end
		*num_read = sf_readf_float(ch->file, out, ch->loop_end - ch->frame);
		// adjust parameters for later
		ch->frame += *num_read;
		out += *num_read * ch->info.channels;
		frame_count -= *num_read;
		// seek to loop_start
		if (!cb_loop(ch))
			return STS_STREAM_COMPLETE;
	} else if (ch->frame >= ch->loop_end) {
		// seek to loop_start
		if (!cb_loop(ch))
			return STS_STREAM_COMPLETE;
	}

	// read remaining data
	sf_count_t n = sf_readf_float(ch->file, out, frame_count);
	*num_read += n;
	ch->frame += n;
	out += n * ch->info.channels;
	frame_count -= n;

	// XXX: This *shouldn't* be necessary, but sometimes libsndfile seems to stop reading
	//      just before the end of file (i.e. ch->frame + frame_count is < ch->info.frames,
	//      yet sf_readf_float returns less that the requested amount of frames).
	//      Not sure if this is a bug in xsystem4 or libsndfile
	if (frame_count > 0) {
		if (!cb_loop(ch))
			return STS_STREAM_COMPLETE;
		*num_read += sf_readf_float(ch->file, out, frame_count);
	}

	return STS_STREAM_CONTINUE;
}

static float fade_curve(enum fade_curve curve, float t)
{
	switch (curve) {
	case FADE_CURVE_LOG_IN: return -logf(1.0f - t) / 7.0f;
	case FADE_CURVE_QUAD_OUT: return 1.0f - (1.0f - t) * (1.0f - t);
	case FADE_CURVE_EXPO_OUT: return (100.0f - powf(100.0f, 1.0f - t)) / 99.0f;
	case FADE_CURVE_SINE_IN: return 1.0f - cosf(t * (float)M_PI / 2.0f);
	case FADE_CURVE_SINE_IN_OUT: return (1.0f - cosf(t * (float)M_PI)) / 2.0f;
	case FADE_CURVE_SQRT_IN: return 1.0f - sqrtf(1.0f - t);
	case FADE_CURVE_LINEAR:
	default: return t;
	}
}

/*
 * Calculate the gain for a fade at a given sample.
 */
static float cb_calc_fade(struct fade *fade)
{
	if (fade->elapsed >= fade->frames)
		return fade->stop ? 0.0 : fade->end_volume;

	float progress = (float)fade->elapsed / (float)fade->frames;
	float delta_v = fade->end_volume - fade->start_volume;
	float gain = fade->start_volume + delta_v * fade_curve(fade->curve, progress);
	if (gain < 0.0) return 0.0;
	if (gain > 1.0) return 1.0;
	return gain;
}

static int refill_stream(sts_mixer_sample_t *sample, void *data)
{
	struct channel *ch = data;
	uint_least32_t frames_read;
	memset(ch->data, 0, sizeof(float) * sample->length);

	// read audio data from file
	int r = cb_read_frames(ch, ch->data, CHUNK_SIZE, &frames_read);

	// convert mono to stereo
	if (ch->info.channels == 1) {
		for (int i = CHUNK_SIZE-1; i >= 0; i--) {
			ch->data[i*2+1] = ch->data[i];
			ch->data[i*2] = ch->data[i];
		}
	}

	// reverse LR channels
	else if (ch->swapped) {
		for (int i = 0; i < CHUNK_SIZE; i++) {
			float tmp = ch->data[i*2];
			ch->data[i*2] = ch->data[i*2+1];
			ch->data[i*2+1] = tmp;
		}
	}

	// set gain for fade
	if (ch->fade.fading) {
		float gain = cb_calc_fade(&ch->fade);
		mixers[ch->mixer_no].mixer.voices[ch->voice].gain = gain;
		ch->volume = gain * 100.0;

		ch->fade.elapsed += frames_read;
		if (ch->fade.elapsed >= ch->fade.frames) {
			ch->fade.fading = false;
			ch->volume = ch->fade.end_volume * 100.0;
			if (ch->fade.stop) {
				cb_seek(ch, 0);
				r = STS_STREAM_COMPLETE;
			}
		}
	} else {
		float gain = ch->volume / 100.0;
		mixers[ch->mixer_no].mixer.voices[ch->voice].gain = gain;
	}

	if (r == STS_STREAM_COMPLETE) {
		ch->voice = -1;
	}

	return r;
}

static int refill_mixer(sts_mixer_sample_t *sample, void *data)
{
	struct mixer *mixer = data;
	sts_mixer_mix_audio(&mixer->mixer, &mixer->data, CHUNK_SIZE);
	if (mixer->muted) {
		memset(mixer->data, 0, sizeof(float) * sample->length);
	}

	return STS_STREAM_CONTINUE;
}

int channel_play(struct channel *ch)
{
	SDL_LockAudioDevice(audio_device);
	if (ch->voice >= 0) {
		SDL_UnlockAudioDevice(audio_device);
		return 1;
	}
	memset(ch->data, 0, sizeof(ch->data));
	ch->voice = sts_mixer_play_stream(&mixers[ch->mixer_no].mixer, &ch->stream, 1.0f);
	SDL_UnlockAudioDevice(audio_device);
	return 1;
}

int channel_stop(struct channel *ch)
{
	SDL_LockAudioDevice(audio_device);
	if (ch->voice < 0) {
		SDL_UnlockAudioDevice(audio_device);
		return 1;
	}
	cb_seek(ch, 0);
	sts_mixer_stop_voice(&mixers[ch->mixer_no].mixer, ch->voice);
	ch->voice = -1;
	SDL_UnlockAudioDevice(audio_device);
	return 1;
}

int channel_is_playing(struct channel *ch)
{
	return ch->voice >= 0;
}

int channel_set_mixer(struct channel *ch, int mixer_no)
{
	assert(ch->voice < 0);
	if (mixer_no < 0 || mixer_no >= nr_mixers)
		return 0;
	ch->mixer_no = mixer_no;
	return 1;
}

int channel_get_mixer(struct channel *ch)
{
	return ch->mixer_no;
}

int channel_set_volume(struct channel *ch, int volume)
{
	SDL_LockAudioDevice(audio_device);
	ch->volume = clamp(0, 100, volume);
	ch->fade.fading = false;
	SDL_UnlockAudioDevice(audio_device);
	return 1;
}

int channel_set_loop_count(struct channel *ch, int count)
{
	SDL_LockAudioDevice(audio_device);
	ch->loop_count = max(0, count);
	SDL_UnlockAudioDevice(audio_device);
	return 1;
}

int channel_get_loop_count(struct channel *ch)
{
	return ch->loop_count;
}

int channel_set_loop_start_pos(struct channel *ch, int pos)
{
	SDL_LockAudioDevice(audio_device);
	ch->loop_start = clamp(0, ch->info.frames, pos);
	SDL_UnlockAudioDevice(audio_device);
	return 1;
}

int channel_set_loop_end_pos(struct channel *ch, int pos)
{
	SDL_LockAudioDevice(audio_device);
	ch->loop_end = clamp(0, ch->info.frames, pos);
	SDL_UnlockAudioDevice(audio_device);
	return 1;
}

static void channel_interrupt_fade(struct channel *ch)
{
	SDL_LockAudioDevice(audio_device);
	bool stop = ch->fade.fading && ch->fade.stop;
	ch->fade.fading = false;
	SDL_UnlockAudioDevice(audio_device);
	if (stop)
		channel_stop(ch);
}

int channel_fade(struct channel *ch, int time, int volume, bool stop, enum fade_curve curve)
{
	channel_interrupt_fade(ch);
	if (!time && stop)
		return channel_stop(ch);

	// XXX: Fade with time=0 is used to set volume. This needs to
	//      take effect immediately, not via the audio callback
	//      because the stream isn't necessarily playing yet.
	//      E.g. the below call sequence should fade from 0 -> 33:
	//
	//          SACT2.Music_Fade(ch, 0, 0, 0);
	//          SACT2.Music_Fade(ch, 33, 4000, 0);
	//          SACT2.Music_Play(ch);
	if (!time)
		return channel_set_volume(ch, volume);

	SDL_LockAudioDevice(audio_device);
	ch->fade.fading = true;
	ch->fade.stop = stop;
	ch->fade.start_pos = ch->frame;
	ch->fade.start_volume = (float)ch->volume / 100.0;
	ch->fade.frames = muldiv(time, ch->info.samplerate, 1000);
	ch->fade.elapsed = 0;
	ch->fade.end_volume = clamp(0.0f, 1.0f, (float)volume / 100.0f);
	ch->fade.curve = curve;
	SDL_UnlockAudioDevice(audio_device);
	return 1;
}

int channel_stop_fade(struct channel *ch)
{
	SDL_LockAudioDevice(audio_device);
	// XXX: we need to set the volume to end_volume and potentially stop the
	//      stream here; better to let the callback do it
	ch->fade.elapsed = ch->fade.frames;
	SDL_UnlockAudioDevice(audio_device);
	return 1;
}

int channel_is_fading(struct channel *ch)
{
	return ch->fade.fading;
}

int channel_pause(possibly_unused struct channel *ch)
{
	// NOTE: not implemented in Sengoku Rance's SACT2.dll
	WARNING("channel_pause not implemented");
	return 0;
}

int channel_restart(possibly_unused struct channel *ch)
{
	// NOTE: not implemented in Sengoku Rance's SACT2.dll
	WARNING("channel_restart not implemented");
	return 0;
}

int channel_is_paused(possibly_unused struct channel *ch)
{
	return 0;
}

int channel_get_pos(struct channel *ch)
{
	return muldiv(ch->frame, 1000, ch->info.samplerate);
}

int channel_get_length(struct channel *ch)
{
	// FIXME: how is this different than channel_get_time_length?
	return muldiv(ch->info.frames, 1000, ch->info.samplerate);
}

int channel_get_sample_pos(struct channel *ch)
{
	return ch->frame;
}

int channel_get_sample_length(struct channel *ch)
{
	return ch->info.frames;
}

int channel_seek(struct channel *ch, int pos)
{
	// NOTE: SACT2.Music_Seek doesn't seem to do anything in Sengoku Rance...
	SDL_LockAudioDevice(audio_device);
	int r = cb_seek(ch, muldiv(pos, ch->info.samplerate, 1000));
	SDL_UnlockAudioDevice(audio_device);
	return r;
}

int channel_reverse_LR(struct channel *ch)
{
	ch->swapped = !ch->swapped;
	return 1;
}

int channel_get_volume(struct channel *ch)
{
	return ch->volume;
}

int channel_get_time_length(struct channel *ch)
{
	return muldiv(ch->info.frames, 1000, ch->info.samplerate);
}

int channel_get_data_no(struct channel *ch)
{
	return ch->dfile ? ch->dfile->no : -1;
}

static sf_count_t channel_vio_get_filelen(void *data)
{
	return ((struct channel*)data)->dfile->size;
}

static sf_count_t channel_vio_seek(sf_count_t offset, int whence, void *data)
{
	struct channel *ch = data;
	switch (whence) {
	case SEEK_CUR:
		ch->offset += offset;
		break;
	case SEEK_SET:
		ch->offset = offset;
		break;
	case SEEK_END:
		ch->offset = ch->dfile->size + offset;
		break;
	}
	ch->offset = clamp(0, (sf_count_t)ch->dfile->size, ch->offset);
	return ch->offset;
}

static sf_count_t channel_vio_read(void *ptr, sf_count_t count, void *data)
{
	struct channel *ch = data;
	sf_count_t c = min(count, (sf_count_t)ch->dfile->size - ch->offset);
	memcpy(ptr, ch->dfile->data + ch->offset, c);
	ch->offset += c;
	return c;
}

static sf_count_t channel_vio_write(possibly_unused const void *ptr,
				    possibly_unused sf_count_t count,
				    possibly_unused void *user_data)
{
	ERROR("sndfile vio write not supported");
}

static sf_count_t channel_vio_tell(void *data)
{
	return ((struct channel*)data)->offset;
}

static SF_VIRTUAL_IO channel_vio = {
	.get_filelen = channel_vio_get_filelen,
	.seek = channel_vio_seek,
	.read = channel_vio_read,
	.write = channel_vio_write,
	.tell = channel_vio_tell
};

static bool init_channel(struct channel *ch)
{
	if (sf_error(ch->file) != SF_ERR_NO_ERROR) {
		WARNING("sf_open_virtual failed: %s", sf_strerror(ch->file));
		return false;
	}
	if (ch->info.channels > 2) {
		WARNING("Audio file has more than 2 channels");
		return false;
	}

	// create stream
	ch->stream.userdata = ch;
	ch->stream.callback = refill_stream;
	ch->stream.sample.frequency = ch->info.samplerate;
	ch->stream.sample.audio_format = STS_MIXER_SAMPLE_FORMAT_FLOAT;
	ch->stream.sample.length = CHUNK_SIZE * 2;
	ch->stream.sample.data = ch->data;
	ch->voice = -1;

	ch->volume = 100;
	ch->loop_start = 0;
	ch->loop_end = ch->info.frames;
	ch->loop_count = 1;
	ch->mixer_no = 0;

	return true;
}

struct channel *channel_open_archive_data(struct archive_data *dfile)
{
	struct channel *ch = xcalloc(1, sizeof(struct channel));
	ch->dfile = dfile;

	// open file
	ch->file = sf_open_virtual(&channel_vio, SFM_READ, &ch->info, ch);

	if (!init_channel(ch)) {
		archive_free_data(dfile);
		if (ch->file)
			sf_close(ch->file);
		free(ch);
		return NULL;
	}
	return ch;
}

struct channel *channel_open_file(const char *path)
{
	struct channel *ch = xcalloc(1, sizeof(struct channel));
#ifdef _WIN32
	wchar_t *wpath = utf8_to_wchar(path);
	ch->file = sf_wchar_open(wpath, SFM_READ, &ch->info);
	free(wpath);
#else
	ch->file = sf_open(path, SFM_READ, &ch->info);
#endif

	if (!init_channel(ch)) {
		if (ch->file)
			sf_close(ch->file);
		free(ch);
		return NULL;
	}
	return ch;
}

void channel_close(struct channel *ch)
{
	channel_stop(ch);
	sf_close(ch->file);
	if (ch->dfile)
		archive_free_data(ch->dfile);
	free(ch);
}

// "マスター"
#define SJIS_MASTER "\x83\x7d\x83\x58\x83\x5e\x81\x5b"
// "音声"
#define SJIS_VOICE  "\x89\xb9\x90\xba"
// "Ｅ＿サウンドグループ設定"
#define SJIS_SOUND_GROUP_TABLE "\x82\x64\x81\x51\x83\x54\x83\x45\x83\x93\x83\x68\x83\x4f\x83\x8b\x81\x5b\x83\x76\x90\xdd\x92\xe8"
// "デフォルトボリューム"
#define SJIS_DEFAULT_VOLUME "\x83\x66\x83\x74\x83\x48\x83\x8b\x83\x67\x83\x7b\x83\x8a\x83\x85\x81\x5b\x83\x80"
// "対応音声グループ番号"
#define SJIS_VOICE_GROUP_NO "\x91\xce\x89\x9e\x89\xb9\x90\xba\x83\x4f\x83\x8b\x81\x5b\x83\x76\x94\xd4\x8d\x86"

static void mixer_add_child(struct mixer *parent, struct mixer *child)
{
	child->parent = parent;
	parent->children = xrealloc_array(parent->children, parent->nr_children,
					  parent->nr_children + 1, sizeof(struct mixer *));
	parent->children[parent->nr_children++] = child;
}

static bool mixer_init_from_ex(void)
{
	if (!config.ex_path)
		return false;
	struct ex *ex = ex_read_file(config.ex_path);
	if (!ex)
		return false;

	bool ok = false;
	struct ex_table *table = ex_get_table(ex, SJIS_SOUND_GROUP_TABLE);
	if (!table)
		goto done;
	int default_vol_col = ex_col_from_name(table, SJIS_DEFAULT_VOLUME);
	if (default_vol_col < 0)
		goto done;
	int voice_group_col = ex_col_from_name(table, SJIS_VOICE_GROUP_NO);

	int count = 0;
	while (ex_row_at_int_key(table, count) >= 0)
		count++;
	if (count <= 0)
		goto done;

	nr_mixers = count;
	nr_public_mixers = count;
	mixers = xcalloc(nr_mixers, sizeof(struct mixer));
	master = &mixers[0];

	for (int i = 0; i < nr_mixers; i++) {
		int row = ex_row_at_int_key(table, i);
		if (i < (int)config.mixer_nr_channels)
			mixers[i].name = strdup(config.mixer_channels[i]);
		else
			mixers[i].name = strdup("");

		int volume = 80;
		struct ex_value *vol_v = ex_table_get(table, row, default_vol_col);
		if (vol_v) {
			if (vol_v->type == EX_FLOAT)
				volume = clamp(0, 100, (int)lroundf(vol_v->f * 100.0f));
			else if (vol_v->type == EX_INT)
				volume = clamp(0, 100, vol_v->i);
		}
		mixers[i].default_volume = volume;

		if (i > 0) {
			// In KiwiSoundEngine, groups 0-5 are fixed
			// (0: Master, 1: BGM, 2: SE, 3: Voice, 4: GimicSE, 5: BackVoice):
			// groups 1-5 have parent 0, and groups 6+ have parent 5 if
			// 対応音声グループ番号 >= 0 or parent 3 otherwise.
			int parent_idx = 0;
			if (i >= 6) {
				int voice_group = -1;
				if (voice_group_col >= 0) {
					struct ex_value *vg_v = ex_table_get(table, row, voice_group_col);
					if (vg_v && vg_v->type == EX_INT)
						voice_group = vg_v->i;
				}
				parent_idx = voice_group >= 0 ? 5 : 3;
				if (parent_idx >= nr_mixers)
					parent_idx = 0;
			}
			mixer_add_child(&mixers[parent_idx], &mixers[i]);
		}
	}
	ok = true;
done:
	ex_free(ex);
	return ok;
}

static void mixer_init_from_ini(void)
{
	// initialize mixer naming
	if (!config.mixer_nr_channels) {
		nr_mixers = 3;
		nr_public_mixers = 0;
		mixers = xcalloc(nr_mixers, sizeof(struct mixer));
		mixers[0].name = strdup("Music");
		mixers[1].name = strdup("Sound");
		mixers[2].name = strdup("Master");
		master = &mixers[2];
	} else {
		// NOTE: Older games don't have an explicit master channel.
		//       We add an extra mixer in this case for consistency.
		int need_master = 1;
		if (!strcmp(config.mixer_channels[0], "Master") || !strcmp(config.mixer_channels[0], SJIS_MASTER)) {
			need_master = 0;
		}
		nr_public_mixers = config.mixer_nr_channels;
		nr_mixers = config.mixer_nr_channels + need_master;
		mixers = xcalloc(nr_mixers, sizeof(struct mixer));
		for (unsigned i = 0; i < config.mixer_nr_channels; i++) {
			mixers[i].name = strdup(config.mixer_channels[i]);
		}
		if (need_master) {
			mixers[nr_mixers-1].name = strdup("Master");
			master = &mixers[nr_mixers-1];
		} else {
			master = &mixers[0];
		}
	}

	// initialize mixer hierarchy
	// NOTE: "Master" and "Voice" are special nodes; all channels following
	//       them in the list become their children. This appears to be
	//       hardcoded behavior in system 4.
	struct mixer *parent = master;
	for (int i = 0; i < nr_mixers; i++) {
		if (&mixers[i] == master)
			continue;
		mixer_add_child(parent, &mixers[i]);
		if (!strcmp(mixers[i].name, "Voice") || !strcmp(mixers[i].name, SJIS_VOICE)) {
			parent = &mixers[i];
		}
	}

	for (int i = 0; i < nr_mixers; i++) {
		mixers[i].default_volume = i < (int)config.mixer_nr_channels
			? config.mixer_volumes[i]
			: config.default_volume;
	}
}

void mixer_init(void)
{
	if (!mixer_init_from_ex())
		mixer_init_from_ini();

	// initialize mixers
	for (int i = 0; i < nr_mixers; i++) {
		sts_mixer_init(&mixers[i].mixer, 44100, STS_MIXER_SAMPLE_FORMAT_FLOAT);
		mixers[i].mixer.gain = clamp(0.0f, 1.0f, (float)mixers[i].default_volume / 100.0f);
	}

	// initialize mixer streams
	for (int i = 0; i < nr_mixers; i++) {
		if (&mixers[i] == master)
			continue;
		mixers[i].stream.userdata = &mixers[i];
		mixers[i].stream.callback = refill_mixer;
		mixers[i].stream.sample.frequency = 44100;
		mixers[i].stream.sample.audio_format = STS_MIXER_SAMPLE_FORMAT_FLOAT;
		mixers[i].stream.sample.length = CHUNK_SIZE * 2;
		mixers[i].stream.sample.data = mixers[i].data;
		mixers[i].voice = sts_mixer_play_stream(&mixers[i].parent->mixer, &mixers[i].stream, 1.0f);
	}

	// initialize SDL audio
	SDL_AudioSpec have;
	SDL_AudioSpec want = {
		.format = AUDIO_F32,
		.freq = 44100,
		.channels = 2,
		.samples = CHUNK_SIZE,
		.callback = audio_callback,
	};
	audio_device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
	SDL_PauseAudioDevice(audio_device, 0);
}

int mixer_get_numof(void)
{
	// Return the number of public mixers (from EX sound group table or
	// System40.ini), even if xsystem4 added an extra master mixer.
	return nr_public_mixers;
}

const char *mixer_get_name(int n)
{
	if (n < 0 || n >= nr_public_mixers)
		return NULL;
	return mixers[n].name;
}

int mixer_set_name(int n, const char *name)
{
	if (n < 0 || n >= nr_public_mixers)
		return 0;
	free(mixers[n].name);
	mixers[n].name = strdup(name);
	return 1;
}

int mixer_get_volume(int n, int *volume)
{
	if (n < 0 || n >= nr_public_mixers) {
		return 0;
	}
	SDL_LockAudioDevice(audio_device);
	*volume = clamp(0, 100, (int)(mixers[n].mixer.gain * 100));
	SDL_UnlockAudioDevice(audio_device);
	return 1;
}

int mixer_get_default_volume(int n, int *volume)
{
	if (n < 0 || n >= nr_public_mixers)
		return 0;
	*volume = mixers[n].default_volume;
	return 1;
}

float mixer_get_effective_volume(int n)
{
	if (n < 0 || n >= nr_mixers)
		return 0.0f;
	SDL_LockAudioDevice(audio_device);
	float volume = 1.0f;
	for (struct mixer *m = &mixers[n]; m; m = m->parent) {
		if (m->muted) {
			volume = 0.0f;
			break;
		}
		volume *= m->mixer.gain;
	}
	SDL_UnlockAudioDevice(audio_device);
	return volume;
}

int mixer_set_volume(int n, int volume)
{
	if (n < 0 || n >= nr_public_mixers)
		return 0;
	SDL_LockAudioDevice(audio_device);
	mixers[n].mixer.gain = clamp(0.0f, 1.0f, (float)volume / 100.0f);
	SDL_UnlockAudioDevice(audio_device);
	return 1;
}
int mixer_get_mute(int n, int *mute)
{
	if (n < 0 || n >= nr_public_mixers)
		return 0;
	*mute = mixers[n].muted;
	return 1;
}

int mixer_set_mute(int n, int mute)
{
	if (n < 0 || n >= nr_public_mixers)
		return 0;
	mixers[n].muted = !!mute;
	return 1;
}

int mixer_stream_play(sts_mixer_stream_t* stream, int volume)
{
	SDL_LockAudioDevice(audio_device);
	float gain = clamp(0.0f, 1.0f, (float)volume / 100.0f);
	int voice = sts_mixer_play_stream(&master->mixer, stream, gain);
	SDL_UnlockAudioDevice(audio_device);
	return voice;
}

bool mixer_stream_set_volume(int voice, int volume)
{
	if (voice < 0 || voice >= STS_MIXER_VOICES)
		return false;
	SDL_LockAudioDevice(audio_device);
	master->mixer.voices[voice].gain = clamp(0.0f, 1.0f, (float)volume / 100.0f);
	SDL_UnlockAudioDevice(audio_device);
	return true;
}

void mixer_stream_stop(int voice)
{
	SDL_LockAudioDevice(audio_device);
	sts_mixer_stop_voice(&master->mixer, voice);
	SDL_UnlockAudioDevice(audio_device);
}
