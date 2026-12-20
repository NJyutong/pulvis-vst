#pragma once
#include "engine.hpp"
#include <mutex>
#include "pluginterfaces/gui/iplugview.h"
#include "public.sdk/source/vst/vsteditcontroller.h"

namespace pulvis {
class FreezeController : public Steinberg::Vst::EditController {
public:
    FreezeDisplay latestDisplay();
    int language{};
    int displayMode{};
    int overlay{};
    double logicalEditorWidth{800.};
    Steinberg::tresult PLUGIN_API notify(Steinberg::Vst::IMessage* message) override;
private:
    std::mutex displayGate;
    FreezeDisplay received{};
};
Steinberg::IPlugView* createFreezeView(FreezeController& controller);
}
