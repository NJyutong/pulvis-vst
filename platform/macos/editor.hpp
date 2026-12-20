#pragma once
// Included from editor_view.hpp after the shared EditorEvents interface.
namespace pulvis {
class EditorView : public Steinberg::CPluginView, public EditorEvents {
    double& logicalWidth;
    void* native{};
    bool acceptsFiles;
protected:
    explicit EditorView(double& width,const wchar_t*,bool files=false);
    void redraw();
    void capturePointer() {} // AppKit sends mouseDragged and mouseUp to the original view.
    void openNumeric(int id,int cx,int vy,const std::wstring& value);
    void removedFromParent() override;
public:
    Steinberg::tresult PLUGIN_API isPlatformTypeSupported(Steinberg::FIDString) override;
    Steinberg::tresult PLUGIN_API attached(void*,Steinberg::FIDString) override;
    Steinberg::tresult PLUGIN_API onSize(Steinberg::ViewRect*) override;
    Steinberg::tresult PLUGIN_API canResize() override { return Steinberg::kResultTrue; }
    Steinberg::tresult PLUGIN_API checkSizeConstraint(Steinberg::ViewRect* area) override {
        return panel::constrain(area,rect);
    }
};
std::wstring chooseMacWave(int language);
}
