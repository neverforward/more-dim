#include "mod/generator/flat-dimension/FlatDimension.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/server/ServerStartedEvent.h"

#include "more_dimensions/api/dimension/CustomDimensionManager.h"

static bool reg = [] {
    using namespace ll::event;
    EventBus::getInstance().emplaceListener<ServerStartedEvent>([](ServerStartedEvent&) {
        more_dimensions::CustomDimensionManager::getInstance()
            .addDimension<flat_dimension::FlatDimension>("flat_iron", "minecraft:iron_ore", "minecraft:bedrock");
    });
    return true;
}();