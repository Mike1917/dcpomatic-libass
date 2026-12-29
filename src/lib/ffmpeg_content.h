/*
    Copyright (C) 2013-2016 Carl Hetherington <cth@carlh.net>

    This file is part of DCP-o-matic.

    DCP-o-matic is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    DCP-o-matic is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with DCP-o-matic.  If not, see <http://www.gnu.org/licenses/>.

*/


#ifndef DCPOMATIC_FFMPEG_CONTENT_H
#define DCPOMATIC_FFMPEG_CONTENT_H


#include "audio_stream.h"
#include "content.h"
#include "filter.h"


struct AVFormatContext;
struct AVStream;


class FFmpegAudioStream;
class FFmpegSubtitleStream;
class Filter;
class VideoContent;
struct ffmpeg_pts_offset_test;
struct audio_sampling_rate_test;


class FFmpegContentProperty
{
public:
	static int constexpr SUBTITLE_STREAMS = 100;
	/** The chosen subtitle stream, or something about it */
	static int constexpr SUBTITLE_STREAM = 101;
	static int constexpr FILTERS = 102;
	static int constexpr KDM = 103;
	static int constexpr LIBASS_BINDING = 104;
};


enum class LibassSource
{
	DISABLED,
	EXTERNAL_FILE,
	EMBEDDED_TRACK
};


struct LibassBinding
{
	LibassSource source = LibassSource::DISABLED;
	/** True once this content has been explicitly managed by the libass UI.
	 *  This remains true when source is DISABLED so complex ASS/SSA cannot
	 *  silently fall back to DCP-o-matic's native SSA parser.
	 */
	bool managed = false;
	/** Last external ASS selected for this video.  It is retained while another
	 * source is active and only used when source is EXTERNAL_FILE.
	 */
	boost::optional<boost::filesystem::path> file;
	boost::optional<boost::filesystem::path> fonts_directory;
	/** Last embedded ASS/SSA track selected for this video.  It is retained while
	 * another source is active and only used when source is EMBEDDED_TRACK.
	 */
	boost::optional<int> embedded_track;

	bool operator==(LibassBinding const& other) const {
		return source == other.source && managed == other.managed && file == other.file && fonts_directory == other.fonts_directory && embedded_track == other.embedded_track;
	}

	bool operator!=(LibassBinding const& other) const {
		return !(*this == other);
	}
};


class FFmpegContent : public Content
{
public:
	FFmpegContent(boost::filesystem::path);
	FFmpegContent(cxml::ConstNodePtr, boost::optional<boost::filesystem::path> film_directory, int version, std::list<std::string> &);
	FFmpegContent(std::vector<std::shared_ptr<Content>>);

	std::shared_ptr<FFmpegContent> shared_from_this() {
		return std::dynamic_pointer_cast<FFmpegContent>(Content::shared_from_this());
	}

	std::shared_ptr<const FFmpegContent> shared_from_this() const {
		return std::dynamic_pointer_cast<const FFmpegContent>(Content::shared_from_this());
	}

	void examine(std::shared_ptr<const Film> film, std::shared_ptr<Job>, bool tolerant) override;
	void take_settings_from(std::shared_ptr<const Content> c) override;
	std::string summary() const override;
	std::string technical_summary() const override;

	void as_xml(
		xmlpp::Element* element,
		bool with_paths,
		PathBehaviour path_behaviour,
		boost::optional<boost::filesystem::path> film_directory
		) const override;

	dcpomatic::DCPTime full_length(std::shared_ptr<const Film> film) const override;
	dcpomatic::DCPTime approximate_length() const override;

	std::string identifier() const override;

	void set_default_colour_conversion();

	void set_filters(std::vector<Filter> const&);

	std::vector<std::shared_ptr<FFmpegSubtitleStream>> subtitle_streams() const {
		boost::mutex::scoped_lock lm(_mutex);
		return _subtitle_streams;
	}

	std::shared_ptr<FFmpegSubtitleStream> subtitle_stream() const {
		boost::mutex::scoped_lock lm(_mutex);
		return _subtitle_stream;
	}

	std::vector<std::shared_ptr<FFmpegAudioStream>> ffmpeg_audio_streams() const;

	std::vector<Filter> filters() const {
		boost::mutex::scoped_lock lm(_mutex);
		return _filters;
	}

	void set_subtitle_stream(std::shared_ptr<FFmpegSubtitleStream>);

	LibassBinding libass_binding() const {
		boost::mutex::scoped_lock lm(_mutex);
		return _libass_binding;
	}

	void set_libass_binding(LibassBinding const& binding);
	void set_libass_source(LibassSource source);
	void set_libass_external_file(boost::filesystem::path file);
	void set_libass_fonts_directory(boost::optional<boost::filesystem::path> directory);
	void set_libass_embedded_track(int track);
	void disable_libass();

	boost::optional<dcpomatic::ContentTime> first_video() const {
		boost::mutex::scoped_lock lm(_mutex);
		return _first_video;
	}

	void signal_subtitle_stream_changed();

	/** Remove all IDs from any streams we have.  This is only for working around changes
	 *  to stream identification in 2.18.26.
	 */
	void remove_stream_ids();

private:
	void add_properties(std::shared_ptr<const Film> film, std::list<UserProperty> &) const override;

	friend struct ffmpeg_pts_offset_test;
	friend struct audio_sampling_rate_test;

	std::vector<std::shared_ptr<FFmpegSubtitleStream>> _subtitle_streams;
	std::shared_ptr<FFmpegSubtitleStream> _subtitle_stream;
	boost::optional<dcpomatic::ContentTime> _first_video;
	/** Video filters that should be used when generating DCPs */
	std::vector<Filter> _filters;

	boost::optional<AVColorRange> _color_range;
	boost::optional<AVColorPrimaries> _color_primaries;
	boost::optional<AVColorTransferCharacteristic> _color_trc;
	boost::optional<AVColorSpace> _colorspace;
	boost::optional<int> _bits_per_pixel;
	LibassBinding _libass_binding;
};

#endif
