#define CATCH_CONFIG_MAIN
#include "catch2/catch.hpp"
#include "../src/slic3r/GUI/PrepareAms.hpp"
#include <map>

namespace {
using namespace Slic3r::GUI::PrepareAms;

struct Printer;
struct Tray {
    std::string ams_id = "0", id = "2", label = "A3", material = "PLA", color = "000000FF";
    std::string tag_uid, uuid, setting_id, filament_setting_id;
    std::vector<std::string> cols;
    enum class PrintStatus { Idle, Using };
    std::optional<PrintStatus> print_status;
    bool is_exists = true, reading = false;
    std::string get_slot_name(Printer*) const { return label; }
    std::string get_display_filament_type() const { return material; }
    bool is_reading(Printer*) const { return reading; }
};
struct Unit {
    std::string id = "0";
    bool present = true;
    Tray tray;
    std::map<std::string, Tray*> trays{{"2", &tray}};
    bool IsExist() const { return present; }
    std::string GetAmsId() const { return id; }
    const auto& GetTrays() const { return trays; }
};
struct Printer {
    std::string id = "first";
    bool online = true, connected = true, fresh = true, fdm = true;
    bool printing = false, paused = false, is_support_filament_setting_inprinting = false;
    Unit unit;
    std::map<std::string, Unit*> units{{"0", &unit}};
    std::string get_dev_id() const { return id; }
    bool external = false;
    bool IsVirtualTrayId(const std::string&) const { return external; }
    bool is_online() const { return online; }
    bool is_connected() const { return connected; }
    bool is_info_ready() const { return fresh; }
    Printer* GetInfo() { return this; }
    bool IsFdmMode() const { return fdm; }
    Printer* GetFilaSystem() { return this; }
    const auto& GetAmsList() const { return units; }
    bool is_in_printing() const { return printing; }
    bool can_resume() const { return paused; }
};

TEST_CASE("A slot stays bound to its printer, unit and tray") {
    Printer p;
    Unit second;
    second.id = second.tray.ams_id = "128";
    second.tray.label = "HT-A";
    p.units.emplace("128", &second);
    const auto slots = slots_for(&p);
    REQUIRE(slots.size() == 2);
    CHECK(slots[0].label == "A3");
    CHECK(slots[0].tray == 2);
    CHECK(slots[1].unit == 128);
    CHECK(still_editable(&p, slots[0]));
    p.id = "second";
    CHECK_FALSE(still_editable(&p, slots[0]));
    CHECK_FALSE(still_editable<Printer>(nullptr, slots[0]));
}

TEST_CASE("Stale or unsafe targets cannot be saved") {
    Printer p;
    const auto slot = slots_for(&p).at(0);
    SECTION("offline") { p.online = false; }
    SECTION("disconnected") { p.connected = false; }
    SECTION("waiting for status") { p.fresh = false; }
    SECTION("non FDM") { p.fdm = false; }
    SECTION("external spool") { p.external = true; }
    SECTION("active tray") {
        p.printing = p.is_support_filament_setting_inprinting = true;
        p.unit.tray.print_status = Tray::PrintStatus::Using;
    }
    SECTION("AMS disconnected") { p.unit.present = false; }
    SECTION("empty") { p.unit.tray.is_exists = false; CHECK(slots_for(&p)[0].state == State::Empty); }
    SECTION("reading") { p.unit.tray.reading = true; CHECK(slots_for(&p)[0].state == State::Reading); }
    SECTION("material") { p.unit.tray.material = "PETG"; }
    SECTION("colour") { p.unit.tray.color = "FFFFFFFF"; }
    SECTION("preset") { p.unit.tray.setting_id = "different"; }
    SECTION("profile") { p.unit.tray.filament_setting_id = "different"; }
    SECTION("multi-colour") { p.unit.tray.cols = {"000000FF", "FFFFFFFF"}; }
    SECTION("wrong AMS") { p.unit.tray.ams_id = "1"; }
    SECTION("wrong tray") { p.unit.tray.id = "0"; }
    SECTION("wrong unit key") { p.unit.id = "1"; }
    SECTION("no printer id") { p.id.clear(); }
    SECTION("no slot label") { p.unit.tray.label.clear(); }
    SECTION("RFID") { p.unit.tray.tag_uid = "new"; }
    SECTION("same colour, different spool") { p.unit.tray.uuid = "different"; }
    SECTION("slot remapped") { p.unit.tray.label = "B3"; }
    SECTION("paused") { p.paused = true; }
    SECTION("printing") { p.printing = true; CHECK(slots_for(&p)[0].state == State::Locked); }
    CHECK_FALSE(still_editable(&p, slot));
}

TEST_CASE("Follow printer editing capabilities and allow unknown loaded filament") {
    Printer p;
    p.printing = p.is_support_filament_setting_inprinting = true;
    p.unit.tray.material.clear();
    CHECK(slots_for(&p).at(0).state == State::Ready);
    p.unit.tray.is_exists = false;
    CHECK_FALSE(still_editable(&p, slots_for(&p).at(0)));
}

TEST_CASE("Only the selected slot must stay unchanged") {
    Printer p;
    Tray neighbour;
    neighbour.label = "A1";
    neighbour.id = "0";
    p.unit.trays.emplace("0", &neighbour);
    const auto slots = slots_for(&p);
    REQUIRE(slots.size() == 2);
    CHECK(slots[0].tray == 0);
    CHECK(slots[1].tray == 2);
    neighbour.material = "PETG";
    CHECK_FALSE(still_editable(&p, slots[0]));
    CHECK(still_editable(&p, slots[1]));
    p.unit.trays.erase("2");
    CHECK_FALSE(still_editable(&p, slots[1]));
}

TEST_CASE("Invalid addresses never default to another slot") {
    Printer p;
    for (auto key : {"", "-1", " 0", "1a", "02", "9999999999999999"}) {
        p.unit.trays = {{key, &p.unit.tray}};
        p.unit.tray.id = key;
        CHECK(slots_for(&p).empty());
    }
    p.unit.trays = {{"1", nullptr}, {"2", &p.unit.tray}};
    p.units.emplace("1", nullptr);
    CHECK(slots_for(&p).empty());
}
} // namespace
