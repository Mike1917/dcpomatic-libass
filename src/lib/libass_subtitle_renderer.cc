/*
    Copyright (C) 2026

    This file is part of DCP-o-matic.
*/

#include "dcpomatic_log.h"
#include "exceptions.h"
#include "ffmpeg_content.h"
#include "image.h"
#include "libass_subtitle_renderer.h"
#include <ass/ass.h>
#include <dcp/types.h>
#include <fmt/format.h>
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstring>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}

#include "i18n.h"


using std::make_shared;
using std::set;
using std::shared_ptr;
using std::string;
using std::vector;
using boost::optional;
using dcp::Size;
using namespace dcpomatic;


static bool
is_font_warning(string message)
{
	std::transform(message.begin(), message.end(), message.begin(), [](unsigned char c) { return std::tolower(c); });
	return message.find("failed to find") != string::npos ||
		message.find("using default font") != string::npos ||
		message.find("fallback") != string::npos ||
		(message.find("glyph") != string::npos && message.find("not found") != string::npos);
}


bool
libass_font_attachment(int codec_id, string mime_type, string filename)
{
	if (codec_id == AV_CODEC_ID_TTF || codec_id == AV_CODEC_ID_OTF) {
		return true;
	}
	std::transform(mime_type.begin(), mime_type.end(), mime_type.begin(), [](unsigned char c) { return std::tolower(c); });
	std::transform(filename.begin(), filename.end(), filename.begin(), [](unsigned char c) { return std::tolower(c); });
	if (
		mime_type == "font/ttf" ||
		mime_type == "font/otf" ||
		mime_type == "application/x-truetype-font" ||
		mime_type == "application/x-font-ttf" ||
		mime_type == "application/vnd.ms-opentype" ||
		mime_type == "application/x-font-opentype"
		) {
		return true;
	}
	return
		(filename.size() >= 4 && filename.compare(filename.size() - 4, 4, ".ttf") == 0) ||
		(filename.size() >= 4 && filename.compare(filename.size() - 4, 4, ".otf") == 0);
}


void
LibassSubtitleRenderer::message_callback(int level, char const* format, va_list args, void* data)
{
	char buffer[2048];
	va_list copy;
	va_copy(copy, args);
	vsnprintf(buffer, sizeof(buffer), format, copy);
	va_end(copy);

	string message(buffer);
	while (!message.empty() && (message.back() == '\n' || message.back() == '\r')) {
		message.pop_back();
	}

	auto renderer = static_cast<LibassSubtitleRenderer*>(data);
	if (renderer && is_font_warning(message)) {
		renderer->_font_warnings.insert(message);
	}

	if (level <= 2 || is_font_warning(message)) {
		LOG_WARNING("libass: {}", message);
	} else if (level <= 4) {
		LOG_GENERAL("libass: {}", message);
	}
}


void
LibassSubtitleRenderer::initialise_library(optional<string> fonts_directory)
{
	_library = ass_library_init();
	if (!_library) {
		throw DecodeError(N_("could not initialise libass"));
	}
	ass_set_message_cb(_library, &LibassSubtitleRenderer::message_callback, this);

	ass_set_extract_fonts(_library, 1);
	if (fonts_directory) {
		ass_set_fonts_dir(_library, fonts_directory->c_str());
		LOG_GENERAL(N_("libass font directory {}"), *fonts_directory);
	}
}


void
LibassSubtitleRenderer::preflight_fonts()
{
	if (!_renderer || !_track) {
		return;
	}

	/* Font selection is independent of the source picture.  Rendering one
	 * instant inside every event forces libass to resolve all style fonts and
	 * glyph fallbacks without decoding the video or writing intermediate media.
	 */
	ass_set_frame_size(_renderer, 1920, 1080);
	ass_set_storage_size(_renderer, 1920, 1080);
	ass_set_pixel_aspect(_renderer, 1.0);
	for (int i = 0; i < _track->n_events; ++i) {
		auto const& event = _track->events[i];
		int changed = 0;
		auto const offset = event.Duration > 1 ? std::min<int64_t>(event.Duration / 2, 500) : 0;
		ass_render_frame(_renderer, _track, event.Start + offset, &changed);
	}
}


vector<string>
LibassSubtitleRenderer::font_warnings() const
{
	return vector<string>(_font_warnings.begin(), _font_warnings.end());
}


vector<LibassEmbeddedTrack>
libass_embedded_tracks(boost::filesystem::path const& content)
{
	AVFormatContext* context = nullptr;
	if (avformat_open_input(&context, content.string().c_str(), nullptr, nullptr) < 0) {
		throw DecodeError(fmt::format(N_("could not open {} to inspect embedded ASS/SSA tracks"), content.string()));
	}

	vector<LibassEmbeddedTrack> result;
	try {
		avformat_find_stream_info(context, nullptr);
		int number = 0;
		for (uint32_t i = 0; i < context->nb_streams; ++i) {
			auto stream = context->streams[i];
			auto const codec = stream->codecpar->codec_id;
			if (stream->codecpar->codec_type != AVMEDIA_TYPE_SUBTITLE || (codec != AV_CODEC_ID_ASS && codec != AV_CODEC_ID_SSA)) {
				continue;
			}

			string name;
			auto language = av_dict_get(stream->metadata, "language", nullptr, 0);
			auto title = av_dict_get(stream->metadata, "title", nullptr, 0);
			if (language) {
				name = language->value;
			}
			if (title) {
				if (!name.empty()) {
					name += " - ";
				}
				name += title->value;
			}
			if (name.empty()) {
				name = N_("untitled");
			}
			result.push_back({number++, static_cast<int>(i), name, avcodec_get_name(codec)});
		}
	} catch (...) {
		avformat_close_input(&context);
		throw;
	}
	avformat_close_input(&context);
	return result;
}


vector<string>
libass_font_warnings(shared_ptr<const FFmpegContent> owner)
{
	if (!owner) {
		return {};
	}
	auto const binding = owner->libass_binding();
	if (binding.source == LibassSource::DISABLED) {
		return {};
	}

	optional<string> fonts_directory;
	if (binding.fonts_directory) {
		fonts_directory = binding.fonts_directory->string();
	}

	if (binding.source == LibassSource::EXTERNAL_FILE) {
		if (!binding.file) {
			throw DecodeError(N_("an external libass source has no ASS file"));
		}
		LibassSubtitleRenderer renderer(binding.file->string(), fonts_directory);
		renderer.preflight_fonts();
		return renderer.font_warnings();
	}
	if (!binding.embedded_track) {
		throw DecodeError(N_("an embedded libass source has no selected track"));
	}

	auto tracks = libass_embedded_tracks(owner->path(0));
	auto selected = std::find_if(tracks.begin(), tracks.end(), [binding](LibassEmbeddedTrack const& track) {
		return track.number == *binding.embedded_track;
	});
	if (selected == tracks.end()) {
		throw DecodeError(fmt::format(N_("embedded ASS/SSA track {} was not found; select an available track before encoding"), *binding.embedded_track));
	}

	AVFormatContext* context = nullptr;
	if (avformat_open_input(&context, owner->path(0).string().c_str(), nullptr, nullptr) < 0) {
		throw DecodeError(fmt::format(N_("could not open {} to inspect embedded ASS/SSA fonts"), owner->path(0).string()));
	}

	AVPacket* packet = nullptr;
	try {
		avformat_find_stream_info(context, nullptr);
		vector<LibassFontAttachment> attachments;
		for (uint32_t i = 0; i < context->nb_streams; ++i) {
			auto stream = context->streams[i];
			auto const codec = stream->codecpar->codec_id;
			auto const filename_entry = av_dict_get(stream->metadata, "filename", nullptr, 0);
			auto const mimetype_entry = av_dict_get(stream->metadata, "mimetype", nullptr, 0);
			auto const filename = filename_entry ? string(filename_entry->value) : fmt::format("attachment-{}", i);
			auto const mimetype = mimetype_entry ? string(mimetype_entry->value) : string();
			if (stream->codecpar->codec_type == AVMEDIA_TYPE_ATTACHMENT &&
				libass_font_attachment(codec, mimetype, filename) &&
				stream->codecpar->extradata && stream->codecpar->extradata_size > 0) {
				LibassFontAttachment attachment;
				attachment.name = filename;
				attachment.data.assign(stream->codecpar->extradata, stream->codecpar->extradata + stream->codecpar->extradata_size);
				attachments.push_back(std::move(attachment));
			}
		}

		auto parameters = context->streams[selected->stream_index]->codecpar;
		LibassSubtitleRenderer renderer(parameters->extradata, parameters->extradata_size, attachments, fonts_directory, selected->number);
		packet = av_packet_alloc();
		if (!packet) {
			throw DecodeError(N_("could not allocate an ASS/SSA font preflight packet"));
		}
		while (av_read_frame(context, packet) >= 0) {
			if (packet->stream_index == selected->stream_index) {
				auto stream = context->streams[packet->stream_index];
				auto timestamp = packet->pts != AV_NOPTS_VALUE ? packet->pts : packet->dts;
				if (timestamp != AV_NOPTS_VALUE) {
					renderer.process_chunk(packet->data, packet->size, ContentTime::from_seconds(timestamp * av_q2d(stream->time_base)), ContentTime::from_seconds(packet->duration * av_q2d(stream->time_base)));
				}
			}
			av_packet_unref(packet);
		}
		renderer.mark_events_preloaded();
		renderer.preflight_fonts();
		auto result = renderer.font_warnings();
		av_packet_free(&packet);
		avformat_close_input(&context);
		return result;
	} catch (...) {
		if (packet) {
			av_packet_free(&packet);
		}
		avformat_close_input(&context);
		throw;
	}
}


void
LibassSubtitleRenderer::initialise_renderer(int font_provider)
{
	_renderer = ass_renderer_init(_library);
	if (!_renderer) {
		ass_library_done(_library);
		_library = nullptr;
		throw DecodeError(N_("could not initialise the libass renderer"));
	}

	ass_set_fonts(_renderer, nullptr, "Liberation Sans", static_cast<ASS_DefaultFontProvider>(font_provider), nullptr, 1);
}


LibassSubtitleRenderer::LibassSubtitleRenderer(string const& ass_file, optional<string> fonts_directory)
{
	initialise_library(fonts_directory);
	initialise_renderer(ASS_FONTPROVIDER_AUTODETECT);
	_track = ass_read_file(_library, const_cast<char*>(ass_file.c_str()), const_cast<char*>("UTF-8"));
	if (!_track) {
		throw DecodeError(fmt::format(N_("libass could not read {}"), ass_file));
	}

	LOG_GENERAL(N_("libass renderer enabled with external file {}"), ass_file);
}


LibassSubtitleRenderer::LibassSubtitleRenderer(
	uint8_t const* codec_private,
	int codec_private_size,
	vector<LibassFontAttachment> const& attachments,
	optional<string> fonts_directory,
	int track
	)
	: _streamed(true)
{
	initialise_library(fonts_directory);
	for (auto const& attachment: attachments) {
		ass_add_font(
			_library,
			attachment.name.c_str(),
			reinterpret_cast<char const*>(attachment.data.data()),
			static_cast<int>(attachment.data.size())
			);
		LOG_GENERAL(N_("libass loaded embedded font attachment {}"), attachment.name);
	}

	/* Do not allow an embedded project to succeed because a matching font is
	 * installed on one workstation but absent on another.
	 */
	initialise_renderer(ASS_FONTPROVIDER_NONE);
	_track = ass_new_track(_library);
	if (!_track) {
		throw DecodeError(N_("libass could not create an embedded subtitle track"));
	}
	if (!codec_private || codec_private_size <= 0) {
		throw DecodeError(N_("embedded ASS/SSA track has no codec-private header"));
	}
	ass_process_codec_private(_track, const_cast<char*>(reinterpret_cast<char const*>(codec_private)), codec_private_size);

	LOG_GENERAL(N_("libass renderer enabled with embedded ASS/SSA track {}"), track);
	LOG_GENERAL(N_("libass loaded {} embedded font attachment(s)"), attachments.size());
}


LibassSubtitleRenderer::~LibassSubtitleRenderer()
{
	if (_track) {
		ass_free_track(_track);
	}
	if (_renderer) {
		ass_renderer_done(_renderer);
	}
	if (_library) {
		ass_library_done(_library);
	}
}


void
LibassSubtitleRenderer::process_chunk(uint8_t const* data, int size, ContentTime start, ContentTime duration)
{
	if (data && size > 0) {
		ass_process_chunk(_track, const_cast<char*>(reinterpret_cast<char const*>(data)), size, std::llrint(start.seconds() * 1000), std::llrint(duration.seconds() * 1000));
	}
}


void
LibassSubtitleRenderer::mark_events_preloaded()
{
	_streamed = false;
}


void
LibassSubtitleRenderer::reset_after_seek()
{
	if (_streamed) {
		ass_flush_events(_track);
		LOG_DEBUG_PLAYER("libass cleared streamed events after seek");
	}
}


shared_ptr<const Image>
LibassSubtitleRenderer::render(shared_ptr<const Image> source, ContentTime time)
{
	auto const size = source->size();
	ass_set_frame_size(_renderer, size.width, size.height);
	ass_set_storage_size(_renderer, size.width, size.height);
	ass_set_pixel_aspect(_renderer, 1.0);

	int changed = 0;
	auto ass_image = ass_render_frame(_renderer, _track, std::llrint(time.seconds() * 1000), &changed);
	if (!ass_image) {
		return source;
	}

	auto output = make_shared<Image>(source, Image::Alignment::PADDED);
	for (auto current = ass_image; current; current = current->next) {
		if (current->w <= 0 || current->h <= 0) {
			continue;
		}

		auto layer = make_shared<Image>(AV_PIX_FMT_BGRA, Size(current->w, current->h), Image::Alignment::PADDED);
		auto const red = static_cast<uint8_t>((current->color >> 24) & 0xff);
		auto const green = static_cast<uint8_t>((current->color >> 16) & 0xff);
		auto const blue = static_cast<uint8_t>((current->color >> 8) & 0xff);
		auto const opacity = static_cast<unsigned int>(255 - (current->color & 0xff));

		for (int y = 0; y < current->h; ++y) {
			auto source_pixel = current->bitmap + y * current->stride;
			auto target_pixel = layer->data()[0] + y * layer->stride()[0];
			for (int x = 0; x < current->w; ++x) {
				target_pixel[0] = blue;
				target_pixel[1] = green;
				target_pixel[2] = red;
				target_pixel[3] = static_cast<uint8_t>((*source_pixel * opacity + 127) / 255);
				++source_pixel;
				target_pixel += 4;
			}
		}

		output->alpha_blend(layer, Position<int>(current->dst_x, current->dst_y));
	}

	return output;
}
