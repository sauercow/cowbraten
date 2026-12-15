#include <RmlUi/Core.h>
#include <RmlUi/Core/ElementInstancer.h>
#include <RmlUi/Core/RenderInterface.h>

#include <iostream>
#include <filesystem>
#include <cstring>
#include "../src/cowbraten/ui/rml_frag_feedback.h"

// Only ASCII fixtures are needed to exercise RmlUi text node lifetime.
std::string cowui::sauertext::utf8(const char *text, std::size_t length)
{
    return std::string(text, length);
}

namespace
{
    int failures = 0;
    int updates = 0;

    void check(bool condition, const char *name)
    {
        std::cout << (condition ? "PASS  " : "FAIL  ") << name << '\n';
        if(!condition) ++failures;
    }

    class CountingElement : public Rml::Element
    {
    public:
        explicit CountingElement(const Rml::String &tag) : Rml::Element(tag) {}
        void OnUpdate() override { ++updates; }
    };

    class NullRenderer : public Rml::RenderInterface
    {
    public:
        Rml::CompiledGeometryHandle CompileGeometry(
            Rml::Span<const Rml::Vertex>, Rml::Span<const int>) override { return 1; }
        void RenderGeometry(Rml::CompiledGeometryHandle, Rml::Vector2f, Rml::TextureHandle) override {}
        void ReleaseGeometry(Rml::CompiledGeometryHandle) override {}
        Rml::TextureHandle LoadTexture(Rml::Vector2i &, const Rml::String &) override { return 0; }
        Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte>, Rml::Vector2i) override { return 0; }
        void ReleaseTexture(Rml::TextureHandle) override {}
        void EnableScissorRegion(bool) override {}
        void SetScissorRegion(Rml::Rectanglei) override {}
    };
}

int main()
{
    NullRenderer renderer;
    Rml::ElementInstancerGeneric<CountingElement> counter_instancer;
    Rml::SetRenderInterface(&renderer);
    if(!Rml::Initialise()) return 1;
    Rml::Factory::RegisterElementInstancer("counter", &counter_instancer);
    auto *context = Rml::CreateContext("test", {800, 600});
    if(!context) return 1;

    Rml::String value = "old";
    auto constructor = context->CreateDataModel("test");
    constructor.Bind("value", &value);
    auto model = constructor.GetModelHandle();
    auto *menu = context->LoadDocumentFromMemory(
        "<rml><head><style>body { width: 100%; } div, counter { display: block; } counter { width: 10px; height: 10px; }</style></head>"
        "<body data-model='test'><div id='items'></div><div id='bound' data-attr-title='value'></div></body></rml>");
    auto *overlay = context->LoadDocumentFromMemory("<rml><body><counter /></body></rml>");
    if(!menu || !overlay) return 1;

    Rml::String items;
    for(int i = 0; i < 2000; ++i) items += "<counter />";
    menu->GetElementById("items")->SetInnerRML(items);
    menu->Show();
    overlay->Show();
    context->Update(false);
    menu->Hide();
    updates = 0;
    for(int frame = 0; frame < 20; ++frame) context->Update(false);
    check(updates == 20, "hidden large menu performs no element updates while overlay stays live");

    value = "new";
    model.DirtyVariable("value");
    context->SetDimensions({1000, 700});
    menu->GetElementById("items")->SetProperty("height", "37px");
    context->Update(false);
    check(menu->GetElementById("bound")->GetAttribute<Rml::String>("title", "") == "new",
        "data bindings synchronize while document is hidden");

    updates = 0;
    menu->Show();
    check(updates == 2000, "Show refreshes every cached element immediately");
    check(menu->GetBox().GetSize(Rml::BoxArea::Content).x == 1000,
        "reopened document uses the resized viewport");
    check(menu->GetElementById("items")->GetBox().GetSize(Rml::BoxArea::Content).y == 37,
        "reopened document applies deferred style and layout changes");
    updates = 0;
    context->Update(false);
    check(updates == 2001, "visible menu and overlay both update");

    menu->Hide();
    updates = 0;
    menu->UpdateDocument();
    check(updates == 2000, "explicit hidden document updates still work");
    updates = 0;
    context->Update();
    check(updates == 2001, "default RmlUi update behavior remains compatible");

    menu->Close();
    context->Update(false);
    check(context->GetNumDocuments() == 1, "closed hidden documents are released");
    cowui::RmlFragFeedback feedback;
    const auto cwd = std::filesystem::current_path();
    if(!std::filesystem::exists("data/cowbraten")) std::filesystem::current_path("..");
    const bool loaded = feedback.init(context);
    std::filesystem::current_path(cwd);
    check(loaded, "load frag feedback document");
    if(loaded)
    {
        cowui::FragFeedbackSnapshot state;
        state.count = 1;
        state.rows[0].timestamp = 100;
        std::strcpy(state.rows[0].attacker, "Touche'");
        std::strcpy(state.rows[0].victim, "<A&B>");
        feedback.sync(state);
        feedback.update(100, true);
        auto *source = feedback.getdocument()->GetElementById("cow-frag-source-0");
        auto *target = feedback.getdocument()->GetElementById("cow-frag-target-0");
        auto first = source->GetFirstChild()->GetObserverPtr();
        for(int i = 1; i <= 60; ++i) feedback.update(100 + i * 16, true);
        check(first && first.get() == source->GetFirstChild() &&
              source->GetInnerRML() == "Touche'" && target->GetInnerRML() == "&lt;A&amp;B&gt;",
            "apostrophes keep the same frag text node and markup remains literal");
        using cowui::FlagIcon;
        check(cowui::flagicon(1, 1) == FlagIcon::Blue && cowui::flagicon(2, 1) == FlagIcon::Red &&
              cowui::flagicon(1, 2) == FlagIcon::Red && cowui::flagicon(2, 2) == FlagIcon::Blue &&
              cowui::flagicon(1, 0) == FlagIcon::Blue && cowui::flagicon(2, 0) == FlagIcon::Red &&
              cowui::flagicon(0, 2) == FlagIcon::Neutral, "flag colors follow both POVs, free spectators and Hold");
        auto *icon = feedback.getdocument()->GetElementById("cow-frag-weapon-icon-0");
        auto display = [&](FlagIcon flag, const char *name, const char *action, const char *file)
        {
            state.rows[0].flag = flag;
            std::strcpy(state.rows[0].attacker, name);
            std::strcpy(state.rows[0].victim, action);
            feedback.sync(state);
            feedback.update(1100, true);
            return icon->GetAttribute<Rml::String>("src", "") == Rml::String("../images/hud/v1/") + file &&
                source->GetInnerRML() == name && target->GetInnerRML() == action;
        };
        check(display(FlagIcon::Red, "Touche'", "STOLE", "flag_red.png") &&
              display(FlagIcon::Blue, "you", "RETURNED", "flag_blue.png") &&
              display(FlagIcon::Neutral, "", "RESET", "flag_neutral.png") &&
              display(FlagIcon::None, "A", "B", "fist.png"),
            "one HUD slot switches among flag actions, automatic resets and normal frags");
        feedback.shutdown(context);
    }
    Rml::Shutdown();
    return failures ? 1 : 0;
}
