/*
    Copyright (C) 2026

    This file is part of DCP-o-matic.
*/

#ifndef DCPOMATIC_LIBASS_PANEL_H
#define DCPOMATIC_LIBASS_PANEL_H

#include "content_sub_panel.h"
#include <memory>
#include <string>
#include <vector>

class FFmpegContent;
class wxChoice;
class wxDirPickerCtrl;
class wxFileDirPickerEvent;
class wxFilePickerCtrl;
class wxStaticText;


class LibassPanel : public ContentSubPanel
{
public:
	explicit LibassPanel(ContentPanel* parent);

	void create() override;
	void film_changed(FilmProperty property) override;
	void film_content_changed(int property) override;
	void content_selection_changed() override;

private:
	std::shared_ptr<FFmpegContent> selected_content();
	void source_changed(wxCommandEvent&);
	void file_changed(wxFileDirPickerEvent&);
	void fonts_changed(wxFileDirPickerEvent&);
	void track_changed(wxCommandEvent&);
	void update_tracks();
	void update();
	void update_status();
	void add_to_grid() override;

	wxStaticText* _content = nullptr;
	wxChoice* _source = nullptr;
	wxFilePickerCtrl* _file = nullptr;
	wxChoice* _track = nullptr;
	wxDirPickerCtrl* _fonts = nullptr;
	wxStaticText* _status = nullptr;
	std::vector<int> _track_numbers;
	std::string _track_error;
	bool _updating = false;
};

#endif
