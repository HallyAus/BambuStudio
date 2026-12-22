#pragma once

#include <charconv>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

class wxWindow;

namespace Slic3r { namespace GUI { namespace PrepareAms {

// Only canonical, numeric, physical AMS addresses can round trip through
// command_ams_filament_settings. Never fall back to tray zero or an external spool.
inline std::optional<int> index(const std::string& id)
{
    int value = -1;
    const auto result = std::from_chars(id.data(), id.data() + id.size(), value);
    if (result.ec != std::errc{} || result.ptr != id.data() + id.size() ||
        value < 0 || std::to_string(value) != id)
        return std::nullopt;
    return value;
}

enum class State { Empty, Reading, Locked, Ready };

struct Slot {
    std::string printer;
    int unit;
    int tray;
    std::string label, material, colour, tag, uuid, preset, profile;
    std::vector<std::string> colours;
    State state;

    bool operator==(const Slot& rhs) const
    {
        return std::tie(printer, unit, tray, label, material, colour, tag, uuid, preset, profile, colours, state)
            == std::tie(rhs.printer, rhs.unit, rhs.tray, rhs.label, rhs.material, rhs.colour, rhs.tag,
                        rhs.uuid, rhs.preset, rhs.profile, rhs.colours, rhs.state);
    }
};

template<class Printer>
bool ready(Printer* printer)
{
    return printer && !printer->get_dev_id().empty() && printer->is_online() &&
           printer->is_connected() && printer->is_info_ready() && printer->GetInfo() &&
           printer->GetInfo()->IsFdmMode() && printer->GetFilaSystem();
}

// The picker retains value snapshots only. The printer and its trays may be
// replaced by the device manager while a menu or a nested dialog is open.
template<class Printer>
std::vector<Slot> slots_for(Printer* printer)
{
    std::vector<Slot> result;
    if (!ready(printer)) return result;
    const bool locked = (printer->is_in_printing() || printer->can_resume()) &&
                        !printer->is_support_filament_setting_inprinting;
    for (const auto& [unit_key, unit] : printer->GetFilaSystem()->GetAmsList()) {
        const auto unit_id = index(unit_key);
        if (!unit_id || !unit || unit->GetAmsId() != unit_key ||
            printer->GetFilaSystem()->IsVirtualTrayId(unit_key) || !unit->IsExist()) continue;
        for (const auto& [tray_key, tray] : unit->GetTrays()) {
            const auto slot_id = index(tray_key);
            if (!slot_id || !tray || tray->id != tray_key || tray->ams_id != unit_key) continue;
            const auto label = tray->get_slot_name(printer);
            if (label.empty()) continue;
            const bool in_use = tray->print_status == decltype(tray->print_status)::value_type::Using;
            const State state = !tray->is_exists ? State::Empty :
                          tray->is_reading(printer) ? State::Reading :
                          (locked || in_use) ? State::Locked : State::Ready;
            result.push_back({printer->get_dev_id(), *unit_id, *slot_id, label, tray->get_display_filament_type(),
                              tray->color, tray->tag_uid, tray->uuid, tray->setting_id, tray->filament_setting_id,
                              tray->cols, state});
        }
    }
    return result;
}

template<class Printer>
bool still_editable(Printer* printer, const Slot& opened)
{
    if (opened.state != State::Ready || !printer || printer->get_dev_id() != opened.printer)
        return false;
    for (const auto& current : slots_for(printer))
        if (current == opened) return true;
    return false;
}

void show(wxWindow* parent);

}}} // namespace Slic3r::GUI::PrepareAms
