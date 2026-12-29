/*
    Copyright (C) 2026

    This file is part of DCP-o-matic.
*/

#ifndef DCPOMATIC_LIBASS_SUBTITLE_RENDERER_H
#define DCPOMATIC_LIBASS_SUBTITLE_RENDERER_H

#include "dcpomatic_time.h"
#include <boost/optional.hpp>
#include <boost/filesystem.hpp>
#include <cstdarg>
#include <memory>
#include <set>
#include <stdint.h>
#include <string>
#include <vector>

class Image;
class FFmpegContent;
struct ass_library;
struct ass_renderer;
struct ass_track;
typedef struct ass_library ASS_Library;
typedef struct ass_renderer ASS_Renderer;
typedef struct ass_track ASS_Track;

#if defined(_WIN32) && !defined(DCPOMATIC_STATIC)
#if defined(DCPOMATIC_BUILDING_LIBDCPOMATIC2)
#define DCPOMATIC_LIBASS_API __declspec(dllexport)
#else
#define DCPOMATIC_LIBASS_API __declspec(dllimport)
#endif
#else
#define DCPOMATIC_LIBASS_API
#endif


struct LibassFontAttachment
{
	std::string name;
	std::vector<uint8_t> data;
};

struct LibassEmbeddedTrack
{
	int number;
	int stream_index;
	std::string name;
	std::string codec;
};

/** Identify a font attachment using both FFmpeg's codec ID and Matroska
 * attachment metadata.  Some valid MKVs expose font data with
 * AV_CODEC_ID_NONE but retain a font MIME type and filename.
 */
DCPOMATIC_LIBASS_API bool libass_font_attachment(int codec_id, std::string mime_type, std::string filename);

/** Return only ASS/SSA subtitle tracks, numbered in the same zero-based order
 * used by LibassEmbeddedTrack and the saved content binding.
 */
DCPOMATIC_LIBASS_API std::vector<LibassEmbeddedTrack> libass_embedded_tracks(boost::filesystem::path const& content);

/** Perform a deterministic, non-video-decoding font pass over every ASS event
 * in one content item's libass source.  Throws DecodeError for an invalid
 * source or embedded track and returns actionable libass fallback warnings.
 */
DCPOMATIC_LIBASS_API std::vector<std::string> libass_font_warnings(std::shared_ptr<const FFmpegContent> content);

/** A content-scoped libass subtitle renderer.
 *
 * It consumes ContentTime timestamps and composites before PlayerVideo applies
 * crop, scale, rotation and placement, so subtitle pixels follow the same
 * video geometry as their owning content.
 */
class LibassSubtitleRenderer
{
public:
	LibassSubtitleRenderer(std::string const& ass_file, boost::optional<std::string> fonts_directory);
	LibassSubtitleRenderer(
		uint8_t const* codec_private,
		int codec_private_size,
		std::vector<LibassFontAttachment> const& attachments,
		boost::optional<std::string> fonts_directory,
		int track
		);
	~LibassSubtitleRenderer();

	LibassSubtitleRenderer(LibassSubtitleRenderer const&) = delete;
	LibassSubtitleRenderer& operator=(LibassSubtitleRenderer const&) = delete;

	void process_chunk(uint8_t const* data, int size, dcpomatic::ContentTime start, dcpomatic::ContentTime duration);
	std::shared_ptr<const Image> render(std::shared_ptr<const Image> source, dcpomatic::ContentTime time);
	void mark_events_preloaded();
	void reset_after_seek();
	void preflight_fonts();
	std::vector<std::string> font_warnings() const;

private:
	static void message_callback(int level, char const* format, va_list args, void* data);
	void initialise_library(boost::optional<std::string> fonts_directory);
	void initialise_renderer(int font_provider);

	ASS_Library* _library = nullptr;
	ASS_Renderer* _renderer = nullptr;
	ASS_Track* _track = nullptr;
	bool _streamed = false;
	std::set<std::string> _font_warnings;
};

#endif
