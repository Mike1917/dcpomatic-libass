/*
    Copyright (C) 2026

    This file is part of DCP-o-matic.
*/

#include "lib/libass_subtitle_renderer.h"
#include <boost/test/unit_test.hpp>
extern "C" {
#include <libavcodec/avcodec.h>
}


BOOST_AUTO_TEST_CASE(libass_font_attachment_identification)
{
	BOOST_CHECK(libass_font_attachment(AV_CODEC_ID_TTF, {}, {}));
	BOOST_CHECK(libass_font_attachment(AV_CODEC_ID_OTF, {}, {}));
	BOOST_CHECK(libass_font_attachment(AV_CODEC_ID_NONE, "font/ttf", "archtura.bin"));
	BOOST_CHECK(libass_font_attachment(AV_CODEC_ID_NONE, "FONT/OTF", "font.bin"));
	BOOST_CHECK(libass_font_attachment(AV_CODEC_ID_NONE, "application/octet-stream", "Berlin Sans FB Regular.TTF"));
	BOOST_CHECK(libass_font_attachment(AV_CODEC_ID_NONE, {}, "ArtificeSSK.otf"));
	BOOST_CHECK(!libass_font_attachment(AV_CODEC_ID_NONE, "application/octet-stream", "cover.jpg"));
}
