// The smallest useful plugin: a page with two rows. launchme sends a request, this answers; it draws the rest.
// What else can be asked for and answered: https://github.com/uxandai/launchme/blob/main/docs/plugins/API.md
#include <plugin.hpp>

namespace {
json::Value handle(const plugin::Request& r) {
    if (r.method != "command") return json::object(); // activate, deactivate…: nothing to do here.
    if (r.command == "again") return plugin::message(r.polish ? "Jeszcze jeden wieczór" : "One more evening");
    plugin::Page page(r.polish ? "Cytaty" : "Quotes");
    page.section(r.polish ? "Na dziś" : "For today");
    page.row("The cake is a lie", plugin::flag(r.settings, "short") ? "" : "Portal, 2007");
    page.command(r.polish ? "Następny" : "Another one", {}, "again", true, "play");
    return page.response();
}
}

LAUNCHME_PLUGIN(handle)
