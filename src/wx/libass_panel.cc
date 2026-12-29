/*
    Copyright (C) 2026

    This file is part of DCP-o-matic.
*/

#include "libass_panel.h"
#include "content_panel.h"
#include "wx_util.h"
#include "lib/ffmpeg_content.h"
#include "lib/libass_subtitle_renderer.h"
#include <ass/ass.h>
#include <dcp/filesystem.h>
#include <wx/filepicker.h>
#include <wx/gbsizer.h>
#include <algorithm>
#include <fmt/format.h>


using std::shared_ptr;


LibassPanel::LibassPanel(ContentPanel* parent)
	: ContentSubPanel(parent, _("ASS / libass"))
{
}


void
LibassPanel::create()
{
	_content = create_label(this, wxEmptyString, false);
	_source = new wxChoice(this, wxID_ANY);
	_source->Append(_("Disabled"));
	_source->Append(_("External ASS file"));
	_source->Append(_("Embedded ASS/SSA track"));
	_file = new wxFilePickerCtrl(this, wxID_ANY, wxEmptyString, _("Choose an ASS subtitle file"), _("ASS subtitle files (*.ass)|*.ass|All files (*.*)|*.*"), wxDefaultPosition, wxDefaultSize, wxFLP_OPEN | wxFLP_FILE_MUST_EXIST | wxFLP_USE_TEXTCTRL);
	_track = new wxChoice(this, wxID_ANY);
	_fonts = new wxDirPickerCtrl(this, wxID_ANY, wxEmptyString, _("Choose a directory containing subtitle fonts"), wxDefaultPosition, wxDefaultSize, wxDIRP_DIR_MUST_EXIST | wxDIRP_USE_TEXTCTRL);
	_status = new wxStaticText(this, wxID_ANY, wxEmptyString);

	_source->Bind(wxEVT_CHOICE, &LibassPanel::source_changed, this);
	_file->Bind(wxEVT_FILEPICKER_CHANGED, &LibassPanel::file_changed, this);
	_fonts->Bind(wxEVT_DIRPICKER_CHANGED, &LibassPanel::fonts_changed, this);
	_track->Bind(wxEVT_CHOICE, &LibassPanel::track_changed, this);

	add_to_grid();
	update();
	layout();
}


void
LibassPanel::add_to_grid()
{
	int row = 0;
	add_label_to_sizer(_grid, this, _("Selected video"), true, wxGBPosition(row, 0));
	_grid->Add(_content, wxGBPosition(row++, 1), wxGBSpan(1, 2), wxEXPAND | wxALIGN_CENTER_VERTICAL);
	add_label_to_sizer(_grid, this, _("Subtitle source"), true, wxGBPosition(row, 0));
	_grid->Add(_source, wxGBPosition(row++, 1), wxGBSpan(1, 2), wxEXPAND);
	add_label_to_sizer(_grid, this, _("External ASS file"), true, wxGBPosition(row, 0));
	_grid->Add(_file, wxGBPosition(row++, 1), wxGBSpan(1, 2), wxEXPAND);
	add_label_to_sizer(_grid, this, _("Embedded track"), true, wxGBPosition(row, 0));
	_grid->Add(_track, wxGBPosition(row++, 1), wxGBSpan(1, 2), wxEXPAND);
	add_label_to_sizer(_grid, this, _("Additional font directory"), true, wxGBPosition(row, 0));
	_grid->Add(_fonts, wxGBPosition(row++, 1), wxGBSpan(1, 2), wxEXPAND);
	_grid->Add(_status, wxGBPosition(row, 0), wxGBSpan(1, 3), wxEXPAND | wxTOP, 8);
	_grid->AddGrowableCol(1, 1);
}


shared_ptr<FFmpegContent>
LibassPanel::selected_content()
{
	auto selection = _parent->selected_ffmpeg();
	if (selection.size() != 1 || !selection.front()->video) {
		return {};
	}
	return selection.front();
}


void
LibassPanel::film_changed(FilmProperty property)
{
	if (property == FilmProperty::CONTENT || property == FilmProperty::CONTENT_ORDER) {
		update();
	}
}


void
LibassPanel::film_content_changed(int property)
{
	if (property == FFmpegContentProperty::LIBASS_BINDING || property == FFmpegContentProperty::SUBTITLE_STREAMS || property == ContentProperty::PATH) {
		update();
	}
}


void
LibassPanel::content_selection_changed()
{
	update();
}


void
LibassPanel::source_changed(wxCommandEvent&)
{
	if (_updating) {
		return;
	}
	auto content = selected_content();
	if (!content) {
		return;
	}
	switch (_source->GetSelection()) {
	case 0:
		content->disable_libass();
		break;
	case 1:
		content->set_libass_source(LibassSource::EXTERNAL_FILE);
		break;
	case 2:
		content->set_libass_source(LibassSource::EMBEDDED_TRACK);
		if (!_track_numbers.empty()) {
			auto const remembered = content->libass_binding().embedded_track;
			auto track = *std::min_element(_track_numbers.begin(), _track_numbers.end());
			if (remembered && std::find(_track_numbers.begin(), _track_numbers.end(), *remembered) != _track_numbers.end()) {
				track = *remembered;
			}
			content->set_libass_embedded_track(track);
		}
		break;
	}
	update();
}


void
LibassPanel::file_changed(wxFileDirPickerEvent&)
{
	if (!_updating && !_file->GetPath().empty()) {
		if (auto content = selected_content()) {
			content->set_libass_external_file(dcp::filesystem::weakly_canonical(wx_to_std(_file->GetPath())));
			update();
		}
	}
}


void
LibassPanel::fonts_changed(wxFileDirPickerEvent&)
{
	if (_updating) {
		return;
	}
	if (auto content = selected_content()) {
		content->set_libass_fonts_directory(_fonts->GetPath().empty() ? boost::optional<boost::filesystem::path>() : boost::optional<boost::filesystem::path>(dcp::filesystem::weakly_canonical(wx_to_std(_fonts->GetPath()))));
		update_status();
	}
}


void
LibassPanel::track_changed(wxCommandEvent&)
{
	if (!_updating && _track->GetSelection() >= 0 && static_cast<size_t>(_track->GetSelection()) < _track_numbers.size()) {
		if (auto content = selected_content()) {
			content->set_libass_embedded_track(_track_numbers[_track->GetSelection()]);
			update_status();
		}
	}
}


void
LibassPanel::update_tracks()
{
	_track->Clear();
	_track_numbers.clear();
	_track_error.clear();
	auto content = selected_content();
	if (!content) {
		return;
	}
	auto const binding = content->libass_binding();
	try {
		for (auto const& track: libass_embedded_tracks(content->path(0))) {
			_track_numbers.push_back(track.number);
			_track->Append(std_to_wx(fmt::format("{}: {} [{}; stream {}]", track.number, track.name, track.codec, track.stream_index)));
			if (binding.embedded_track && track.number == *binding.embedded_track) {
				_track->SetSelection(_track->GetCount() - 1);
			}
		}
	} catch (std::exception const& e) {
		_track_error = e.what();
	}
}


void
LibassPanel::update_status()
{
	auto content = selected_content();
	if (!content) {
		_status->SetLabel(_("Select one FFmpeg video to edit its ASS/libass binding."));
		return;
	}
	auto const binding = content->libass_binding();
	auto const raw_version = ass_library_version();
	auto const version = wxString::Format(wxT("%x.%x.%x"), (raw_version >> 28) & 0xf, (raw_version >> 20) & 0xff, (raw_version >> 12) & 0xff);
	wxString status;
	bool warning = false;
	if (binding.source == LibassSource::DISABLED) {
		status = wxString::Format(_("Renderer: libass %s. ASS rendering is disabled for this video."), version);
	} else if (binding.source == LibassSource::EXTERNAL_FILE) {
		if (!binding.file) {
			status = wxString::Format(_("Renderer: libass %s. Choose an external ASS file to enable rendering."), version);
			warning = true;
		} else {
			status = wxString::Format(_("Renderer: libass %s. External ASS is bound only to this video."), version);
			warning = !dcp::filesystem::is_regular_file(*binding.file);
		}
		if (binding.file && warning) {
			status += _(" The selected ASS file is missing.");
		}
	} else {
		status = wxString::Format(_("Renderer: libass %s. Embedded ASS/SSA and attached fonts belong only to this video."), version);
		if (!_track_error.empty()) {
			status += wxT(" ");
			status += wxString::Format(_("Could not inspect subtitle tracks: %s"), std_to_wx(_track_error));
			warning = true;
		} else if (_track_numbers.empty()) {
			status += _(" No embedded ASS/SSA tracks are available.");
			warning = true;
		} else if (_track->GetSelection() < 0) {
			status += _(" Choose an available embedded ASS/SSA track.");
			warning = true;
		}
	}
	_status->SetForegroundColour(warning ? *wxRED : wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
	_status->SetLabel(status);
	_status->Wrap(620);
}


void
LibassPanel::update()
{
	if (!_source) {
		return;
	}
	_updating = true;
	auto content = selected_content();
	if (content) {
		auto const binding = content->libass_binding();
		_content->SetLabel(std_to_wx(content->path_summary()));
		_source->SetSelection(binding.source == LibassSource::EXTERNAL_FILE ? 1 : (binding.source == LibassSource::EMBEDDED_TRACK ? 2 : 0));
		_file->SetPath(binding.file ? std_to_wx(binding.file->string()) : wxString());
		_fonts->SetPath(binding.fonts_directory ? std_to_wx(binding.fonts_directory->string()) : wxString());
	} else {
		_content->SetLabel(_("No single FFmpeg video selected"));
		_source->SetSelection(0);
		_file->SetPath(wxString());
		_fonts->SetPath(wxString());
	}
	update_tracks();
	bool const enabled = static_cast<bool>(content);
	_source->Enable(enabled);
	_file->Enable(enabled && _source->GetSelection() == 1);
	_track->Enable(enabled && _source->GetSelection() == 2 && !_track_numbers.empty());
	_fonts->Enable(enabled && _source->GetSelection() != 0);
	update_status();
	_updating = false;
	layout();
}
