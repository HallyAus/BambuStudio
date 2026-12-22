#include "PrepareAms.hpp"
#include "AMSMaterialsSetting.hpp"
#include "DeviceCore/DevFilaSystem.h"
#include "DeviceCore/DevInfo.h"
#include "DeviceCore/DevManager.h"
#include "GUI_App.hpp"
#include "I18N.hpp"
#include "Plater.hpp"

#include <algorithm>
#include <wx/button.h>
#include <wx/msgdlg.h>
#include <wx/choice.h>
#include <wx/dcmemory.h>
#include <wx/scrolwin.h>
#include <wx/stattext.h>

namespace Slic3r { namespace GUI { namespace PrepareAms {
namespace {

MachineObject* selected_printer()
{
    auto* manager = wxGetApp().getDeviceManager();
    return manager ? manager->get_selected_machine() : nullptr;
}

wxString description(const Slot& slot)
{
    if (slot.state == State::Empty) return _L("Empty");
    if (slot.state == State::Reading) return _L("Reading RFID");
    return slot.material.empty() ? _L("Set filament") : wxString::FromUTF8(slot.material);
}

class Picker final : public wxDialog {
public:
    explicit Picker(wxWindow* parent)
        : wxDialog(parent, wxID_ANY, _L("Edit AMS"), wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER), timer(this)
    {
        auto* column = new wxBoxSizer(wxVERTICAL);
        const int gap = FromDIP(12);
        column->Add(new wxStaticText(this, wxID_ANY, _L("Printer")), 0, wxLEFT | wxTOP, gap);
        choice = new wxChoice(this, wxID_ANY);
        column->Add(choice, 0, wxEXPAND | wxALL, gap);
        status = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE);
        status->SetMinSize(FromDIP(wxSize(410, 40)));
        column->Add(status, 0, wxEXPAND | wxLEFT | wxRIGHT, gap);
        panel = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(420, 210)), wxVSCROLL);
        panel->SetScrollRate(0, FromDIP(12));
        grid = new wxBoxSizer(wxVERTICAL);
        panel->SetSizer(grid);
        column->Add(panel, 1, wxEXPAND | wxLEFT | wxRIGHT, gap);
        auto* actions = new wxBoxSizer(wxHORIZONTAL);
        sync = new wxButton(this, wxID_ANY, _L("Sync project filaments"));
        sync->SetMinSize(wxSize(sync->GetBestSize().x + FromDIP(22), FromDIP(28)));
        actions->Add(sync);
        actions->AddStretchSpacer();
        auto* close = new wxButton(this, wxID_CANCEL, _L("Close"));
        close->SetMinSize(FromDIP(wxSize(84, 28)));
        actions->Add(close);
        column->Add(actions, 0, wxEXPAND | wxALL, gap);
        SetSizerAndFit(column);
        CentreOnParent();
        wxGetApp().UpdateDlgDarkUI(this);

        choice->Bind(wxEVT_CHOICE, [this](wxCommandEvent& e) {
            const int n = e.GetSelection();
            if (n < 0 || size_t(n) >= ids.size()) return;
            auto* manager = wxGetApp().getDeviceManager();
            auto* current = selected_printer();
            if (manager && manager->get_agent() && (!current || current->get_dev_id() != ids[n])) {
                if (!manager->set_selected_machine(ids[n]))
                    wxMessageBox(_L("Printer unavailable. Please choose another printer."), _L("Edit AMS"), wxOK, this);
            }
            refresh();
        });
        sync->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            auto* printer = selected_printer();
            if (can_sync(printer) && printer->get_dev_id() == displayed && slots_for(printer) == rows)
                EndModal(wxID_OK);
            else
                refresh();
        });
        Bind(wxEVT_TIMER, [this](wxTimerEvent&) { refresh(); }, timer.GetId());
        refresh();
        timer.Start(1000);
    }

    std::string displayed;

private:
    wxTimer timer;
    wxChoice* choice;
    wxStaticText* status;
    wxScrolledWindow* panel;
    wxBoxSizer* grid;
    wxButton* sync;
    std::vector<std::string> ids;
    std::vector<Slot> rows;

    bool can_sync(MachineObject* printer) const
    {
        return ready(printer) && !wxGetApp().plater()->is_background_process_slicing() &&
               wxGetApp().plater()->is_same_printer_for_connected_and_selected(false) &&
               std::any_of(rows.begin(), rows.end(), [](const Slot& s) {
                   return s.state == State::Ready && !s.material.empty();
               });
    }

    void refresh()
    {
        auto* manager = wxGetApp().getDeviceManager();
        auto* printer = selected_printer();
        displayed = printer ? printer->get_dev_id() : std::string();
        std::vector<std::string> next_ids;
        wxArrayString names;
        int selection = wxNOT_FOUND;
        if (manager) {
            for (const auto& [id, machine] : manager->get_my_machine_list()) {
                if (!machine || id.empty()) continue;
                if (id == displayed) selection = static_cast<int>(next_ids.size());
                next_ids.push_back(id);
                // Disambiguate printers with identical names without showing full serial numbers.
                auto label = wxString::FromUTF8(machine->get_dev_name());
                if (label.empty()) label = _L("Printer");
                names.Add(label + "  (" + wxString::FromUTF8(id).Right(4) + ")");
            }
        }
        if (ids != next_ids || names != choice->GetStrings()) {
            ids = std::move(next_ids);
            choice->Set(names);
        }
        if (choice->GetSelection() != selection) choice->SetSelection(selection);
        choice->Enable(!ids.empty());
        if (selection == wxNOT_FOUND || !manager || !manager->get_agent()) printer = nullptr;

        auto next = slots_for(printer);
        wxString message;
        if (!wxGetApp().getAgent() || ids.empty())
            message = _L("Connect a printer in Bambu Studio to see its AMS slots.");
        else if (!printer)
            message = _L("Select a printer to see its AMS slots.");
        else if (!ready(printer))
            message = _L("Waiting for the printer to connect and report its AMS slots.");
        else if (next.empty())
            message = _L("No AMS slots detected on this printer.");
        else if (std::any_of(next.begin(), next.end(), [](const Slot& slot) { return slot.state == State::Locked; }))
            message = _L("Slots in use or locked by the printer cannot be edited.");
        else
            message = _L("Select a slot to edit its filament. Syncing the project is optional.");
        if (status->GetLabel() != message) {
            status->SetLabel(message);
            status->Wrap(status->GetClientSize().x);
        }
        if (rows != next) {
            // Update inventory badges only. Mapping onto the plate stays explicit.
            wxGetApp().sidebar().load_ams_list(printer);
            rows = std::move(next);
            rebuild();
        }
        sync->Enable(can_sync(printer));
    }

    void rebuild()
    {
        panel->Freeze();
        grid->Clear(true);
        for (const auto& slot : rows) {
            const auto title = wxString::FromUTF8(slot.label) + "    " + description(slot);
            auto* button = new wxButton(panel, wxID_ANY, title, wxDefaultPosition,
                                        wxSize(-1, FromDIP(42)), wxBU_LEFT);
            wxGetApp().UpdateDarkUI(button);
            // Reserve the same swatch column for empty and reading slots.
            {
                const int side = FromDIP(20);
                wxBitmap chip(side, side);
                wxMemoryDC dc(chip);
                const bool show_colour = !slot.colour.empty() && slot.state != State::Empty && slot.state != State::Reading;
                dc.SetBrush(wxBrush(show_colour ? DevAmsTray::decode_color(slot.colour) : button->GetBackgroundColour()));
                dc.SetPen(*wxGREY_PEN);
                dc.DrawRectangle(0, 0, side, side);
                dc.SelectObject(wxNullBitmap);
                button->SetBitmap(chip);
                button->SetBitmapMargins(FromDIP(8), 0);
            }
            button->Enable(slot.state == State::Ready);
            button->Bind(wxEVT_BUTTON, [this, slot](wxCommandEvent&) {
                timer.Stop();
                AMSMaterialsSetting::edit_from_prepare(this, slot);
                // Wait until the button handler has returned before replacing its row.
                CallAfter([this] {
                    refresh();
                    timer.Start(1000);
                });
            });
            grid->Add(button, 0, wxEXPAND | wxBOTTOM, FromDIP(5));
        }
        panel->Layout();
        panel->FitInside();
        panel->Thaw();
    }
};
} // namespace

void show(wxWindow* parent)
{
    Picker dialog(parent);
    if (dialog.ShowModal() != wxID_OK) return;
    auto* printer = selected_printer();
    if (ready(printer) && printer->get_dev_id() == dialog.displayed)
        wxGetApp().sidebar().sync_ams_list();
}

}}} // namespace Slic3r::GUI::PrepareAms
