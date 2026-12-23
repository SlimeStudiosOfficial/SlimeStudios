#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <optional>
#include <vector>

class Editor final : public AudioProcessorEditor, private Timer {
public:
    explicit Editor(Processor& proc)
        : AudioProcessorEditor(proc),
          p(proc),
          webView(buildWebOptions())
    {
        addAndMakeVisible(webView);
        setResizable(true, true);
        setResizeLimits(896, 504, 3840, 2160);
        if (auto* c = getConstrainer())
            c->setFixedAspectRatio(16.0 / 9.0);

        restorePresetLabel();
        lastSentParams.fill(-9999.f);

        setSize(1280, 720);
        webView.goToURL(WebBrowserComponent::getResourceProviderRoot());
        startTimerHz(60);
    }

    ~Editor() override {
        stopTimer();
        presetDialog.reset();
    }

    void parentHierarchyChanged() override {
        // Do not rename the DAW host window.
        if (p.wrapperType == AudioProcessor::wrapperType_Standalone)
            if (auto* win = getTopLevelComponent())
                win->setName("Lil Slam2");
    }

    void resized() override {
        webView.setBounds(getLocalBounds());
    }

private:
    Processor& p;
    WebBrowserComponent webView;

    bool uiReady = false;
    double cachedTunerHz = 0.0;
    double tunerHoldSeconds = 0.0;

    String selectedPreset;
    bool selectedValid = false;
    std::array<float, purepreset::referenceTone.size()> selectedValues{};
    std::array<float, purepreset::referenceTone.size()> lastSentParams{};
    float lastSentComp = -1.f;
    bool selectedComp = false;
    String presetStatus;
    std::unique_ptr<AlertWindow> presetDialog;

    static WebBrowserComponent::Resource makeResource(const char* raw, int size, const char* mime) {
        WebBrowserComponent::Resource res;
        res.mimeType = mime;
        if (raw != nullptr && size > 0) {
            const auto* first = reinterpret_cast<const std::byte*>(raw);
            res.data.assign(first, first + size);
        }
        return res;
    }

    static const char* mimeForFile(const String& filename) {
        if (filename.endsWithIgnoreCase(".html")) return "text/html; charset=utf-8";
        if (filename.endsWithIgnoreCase(".png"))  return "image/png";
        if (filename.endsWithIgnoreCase(".webp")) return "image/webp";
        if (filename.endsWithIgnoreCase(".jpg") || filename.endsWithIgnoreCase(".jpeg")) return "image/jpeg";
        return "application/octet-stream";
    }

    static std::optional<WebBrowserComponent::Resource> serveResource(const String& url) {
        auto path = url.upToFirstOccurrenceOf("?", false, false)
                       .upToFirstOccurrenceOf("#", false, false);
        while (path.startsWithChar('/')) path = path.substring(1);
        if (path.containsChar('/'))
            path = path.fromLastOccurrenceOf("/", false, false);
        if (path.isEmpty() || path == "index.html")
            path = "lil_slam2_ui.html";
        if (path == "lil_slam2_chassis.jpg" || path == "lil_slam2_chassis.png")
            path = "lil_slam2_chassis.webp";

        for (int i = 0; i < BinaryData::namedResourceListSize; ++i) {
            const String orig(BinaryData::originalFilenames[i]);
            if (path.equalsIgnoreCase(orig) || path.equalsIgnoreCase(orig.fromLastOccurrenceOf("/", false, false))) {
                int dataSize = 0;
                if (const char* raw = BinaryData::getNamedResource(BinaryData::namedResourceList[i], dataSize))
                    return makeResource(raw, dataSize, mimeForFile(path));
            }
        }
        return std::nullopt;
    }

    WebBrowserComponent::Options buildWebOptions() {
        auto opts = WebBrowserComponent::Options{}
            .withNativeIntegrationEnabled()
            .withKeepPageLoadedWhenBrowserIsHidden()
            .withResourceProvider([](const String& url) { return serveResource(url); });
       #if JUCE_WINDOWS
        opts = opts
            .withBackend(WebBrowserComponent::Options::Backend::webview2)
            .withWinWebView2Options(
                WebBrowserComponent::Options::WinWebView2{}
                    .withUserDataFolder(File::getSpecialLocation(File::tempDirectory)
                                            .getChildFile("LilSlam2_WebView2")));
       #endif
        return opts
            .withEventListener("uiReady", [this](const var&) {
                uiReady = true;
                pushParams(true);
                pushPresets();
            })
            .withEventListener("beginGesture", [this](const var& payload) {
                const auto id = payload.getProperty("id", {}).toString();
                if (auto* param = p.state.getParameter(id))
                    param->beginChangeGesture();
            })
            .withEventListener("setParam", [this](const var& payload) {
                const auto id = payload.getProperty("id", {}).toString();
                if (id == "preamp" || id == "cab") return;
                if (auto* param = p.state.getParameter(id)) {
                    const double v = static_cast<double>(payload.getProperty("value", 0.0));
                    if (!std::isfinite(v)) return;
                    const auto r = param->getNormalisableRange();
                    const float clamped = jlimit(r.start, r.end, static_cast<float>(v));
                    param->setValueNotifyingHost(param->convertTo0to1(clamped));
                }
            })
            .withEventListener("endGesture", [this](const var& payload) {
                const auto id = payload.getProperty("id", {}).toString();
                if (auto* param = p.state.getParameter(id))
                    param->endChangeGesture();
                pushPresets();
            })
            .withEventListener("toggleParam", [this](const var& payload) {
                const auto id = payload.getProperty("id", {}).toString();
                if (id != "boost" && id != "bite" && id != "gate" && id != "comp") return;
                if (auto* param = p.state.getParameter(id)) {
                    const bool on = static_cast<bool>(payload.getProperty("value", false));
                    param->beginChangeGesture();
                    param->setValueNotifyingHost(on ? 1.f : 0.f);
                    param->endChangeGesture();
                }
                pushParams(true);
                pushPresets();
            })
            .withEventListener("recallPreset", [this](const var& payload) {
                const auto name = payload.getProperty("name", {}).toString().trim();
                if (name.isEmpty()) {
                    showPresetMenu();
                    return;
                }
                auto file = presetDirectory().getChildFile(File::createLegalFileName(name) + ".chugpreset");
                recallPreset(file);
            })
            .withEventListener("savePreset", [this](const var& payload) {
                const auto name = payload.getProperty("name", {}).toString().trim();
                if (name.isNotEmpty())
                    saveNamedPreset(name);
                else
                    showSaveDialog();
            })
            .withEventListener("deletePreset", [this](const var& payload) {
                const auto name = payload.getProperty("name", {}).toString().trim();
                if (name.isNotEmpty())
                    selectedPreset = name;
                deleteSelectedPreset();
            });
    }

    // --- Shared CHUGZILLA 2 Preset Bank (macOS: ~/Library/Application Support, Windows: %APPDATA%) ---
    File presetDirectory() const {
       #if JUCE_WINDOWS
        return File::getSpecialLocation(File::userApplicationDataDirectory)
            .getChildFile("CHUGZILLA 2/Presets");
       #else
        return File::getSpecialLocation(File::userHomeDirectory)
            .getChildFile("Library/Application Support/CHUGZILLA 2/Presets");
       #endif
    }

    Array<File> listPresetFiles() const {
        auto files = presetDirectory().findChildFiles(File::findFiles, false, "*.chugpreset");
        struct ByName {
            int compareElements(const File& a, const File& b) const {
                return a.getFileName().compareNatural(b.getFileName());
            }
        } order;
        files.sort(order);
        return files;
    }

    bool presetMatches() const {
        if (!selectedValid) return false;
        size_t k = 0;
        for (const auto& spec : purepreset::referenceTone)
            if (std::abs(p.get(spec.id.data()) - selectedValues[k++]) > 0.00011f)
                return false;
        return (p.get("comp") > 0.5f) == selectedComp;
    }

    void rememberPreset(const String& name) {
        selectedPreset = name;
        selectedValid = true;
        size_t k = 0;
        for (const auto& spec : purepreset::referenceTone)
            selectedValues[k++] = p.get(spec.id.data());
        selectedComp = p.get("comp") > 0.5f;
        p.state.state.setProperty("chugPresetName", name, nullptr);
        presetStatus.clear();
        pushPresets();
    }

    bool readPreset(const File& file, std::array<float, purepreset::referenceTone.size()>& values, bool* outComp = nullptr) {
        if (!file.existsAsFile() || file.getSize() >= 65536) return false;
        auto xml = XmlDocument::parse(file);
        if (!xml || !xml->hasTagName("CHUGZILLA_PRESET") || xml->getIntAttribute("version") != 1)
            return false;
        size_t k = 0;
        for (const auto& spec : purepreset::referenceTone) {
            const String id(spec.id.data());
            auto* param = p.state.getParameter(id);
            if (!param || !xml->hasAttribute(id)) return false;
            auto raw = xml->getStringAttribute(id).toStdString();
            char* end = nullptr;
            double v = std::strtod(raw.c_str(), &end);
            const auto range = param->getNormalisableRange();
            if (end == raw.c_str() || end != raw.c_str() + raw.size() || !std::isfinite(v)
                || v < range.start - 1e-5 || v > range.end + 1e-5)
                return false;
            values[k++] = param->convertTo0to1(
                spec.id == "cab" ? 1.f
                : spec.id == "preamp" ? 0.f
                : jlimit(range.start, range.end, static_cast<float>(v)));
        }
        if (outComp != nullptr)
            *outComp = xml->hasAttribute("comp") && (xml->getDoubleAttribute("comp", 0.0) > 0.5);
        return true;
    }

    void recallPreset(const File& file) {
        std::array<float, purepreset::referenceTone.size()> values{};
        bool compVal = false;
        if (!readPreset(file, values, &compVal)) {
            presetStatus = "Invalid preset: " + file.getFileNameWithoutExtension();
            pushPresets();
            return;
        }
        size_t k = 0;
        for (const auto& spec : purepreset::referenceTone) {
            if (auto* param = p.state.getParameter(String(spec.id.data()))) {
                param->beginChangeGesture();
                param->setValueNotifyingHost(values[k]);
                param->endChangeGesture();
            }
            ++k;
        }
        if (auto* cp = p.state.getParameter("comp")) {
            cp->beginChangeGesture();
            cp->setValueNotifyingHost(compVal ? 1.f : 0.f);
            cp->endChangeGesture();
        }
        rememberPreset(file.getFileNameWithoutExtension());
        pushParams(true);
    }

    void restorePresetLabel() {
        const String name = p.state.state.getProperty("chugPresetName", String{}).toString();
        if (name.isEmpty()) return;
        auto file = presetDirectory().getChildFile(File::createLegalFileName(name) + ".chugpreset");
        std::array<float, purepreset::referenceTone.size()> values{};
        bool compVal = false;
        if (!readPreset(file, values, &compVal)) return;
        selectedComp = compVal;
        size_t k = 0;
        for (const auto& spec : purepreset::referenceTone) {
            auto* param = p.state.getParameter(String(spec.id.data()));
            selectedValues[k] = param->convertFrom0to1(values[k]);
            ++k;
        }
        selectedPreset = name;
        selectedValid = true;
    }

    void saveNamedPreset(String name) {
        name = File::createLegalFileName(name.trim()).trim().substring(0, 100);
        if (name.endsWithIgnoreCase(".chugpreset"))
            name = name.dropLastCharacters(11).trim();
        if (name.isEmpty() || name == "." || name == "..") {
            presetStatus = "Enter a valid preset name";
            pushPresets();
            return;
        }
        auto dir = presetDirectory();
        if (dir.createDirectory().failed()) {
            presetStatus = "Cannot create preset folder";
            pushPresets();
            return;
        }
        auto file = dir.getNonexistentChildFile(name, ".chugpreset", false);
        XmlElement xml("CHUGZILLA_PRESET");
        xml.setAttribute("version", 1);
        for (const auto& spec : purepreset::referenceTone)
            xml.setAttribute(String(spec.id.data()), static_cast<double>(p.get(spec.id.data())));
        xml.setAttribute("comp", p.get("comp") > 0.5f ? 1.0 : 0.0);
        if (file.replaceWithText(xml.toString()))
            rememberPreset(file.getFileNameWithoutExtension());
        else {
            presetStatus = "Save failed";
            pushPresets();
        }
    }

    void showPresetMenu() {
        presetStatus.clear();
        auto files = listPresetFiles();
        PopupMenu menu;
        if (files.isEmpty()) {
            menu.addItem(1, "No saved presets yet", false);
        } else {
            for (int i = 0; i < files.size(); ++i) {
                auto name = files[i].getFileNameWithoutExtension();
                menu.addItem(i + 1, name, true, name == selectedPreset && presetMatches());
            }
        }
        const auto anchor = localAreaToGlobal(Rectangle<int>(
            static_cast<int>(getWidth() * 0.77f),
            static_cast<int>(getHeight() * 0.25f),
            10, 10));
        menu.showMenuAsync(PopupMenu::Options().withTargetScreenArea(anchor),
            [safe = Component::SafePointer<Editor>(this), files](int result) {
                if (safe != nullptr && result > 0 && result <= files.size())
                    safe->recallPreset(files[result - 1]);
            });
    }

    void showSaveDialog() {
        if (presetDialog) return;
        presetDialog = std::make_unique<AlertWindow>(
            "Save a tone",
            "Name your new preset. It will appear in the shared preset bank.",
            MessageBoxIconType::NoIcon, this);
        presetDialog->addTextEditor("name", selectedPreset.isNotEmpty() ? selectedPreset : String("Slam Tone"), "Preset name");
        presetDialog->addButton("Save", 1, KeyPress(KeyPress::returnKey));
        presetDialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
        presetDialog->enterModalState(true, ModalCallbackFunction::create(
            [safe = Component::SafePointer<Editor>(this)](int result) {
                if (safe == nullptr || !safe->presetDialog) return;
                if (result == 1)
                    safe->saveNamedPreset(safe->presetDialog->getTextEditorContents("name"));
                MessageManager::callAsync([safe] { if (safe != nullptr) safe->presetDialog.reset(); });
            }), false);
    }

    void deleteSelectedPreset() {
        if (presetDialog) return;
        if (selectedPreset.isEmpty()) {
            presetStatus = "Select preset to delete";
            pushPresets();
            return;
        }
        auto file = presetDirectory().getChildFile(File::createLegalFileName(selectedPreset) + ".chugpreset");
        if (!file.existsAsFile()) {
            presetStatus = "Preset not found";
            selectedPreset.clear();
            selectedValid = false;
            pushPresets();
            return;
        }
        const String name = selectedPreset;
        presetDialog = std::make_unique<AlertWindow>(
            "Delete preset?",
            "Move '" + name + "' to the Trash? This preset bank is shared with Winter Rampage. Your currently loaded tone will stay unchanged.",
            MessageBoxIconType::WarningIcon, this);
        presetDialog->addButton("Delete", 1);
        presetDialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
        presetDialog->enterModalState(true, ModalCallbackFunction::create(
            [safe = Component::SafePointer<Editor>(this), file, name](int result) {
                if (safe == nullptr || !safe->presetDialog) return;
                if (result == 1) {
                    if (file.moveToTrash()) {
                        if (safe->selectedPreset == name) {
                            safe->selectedPreset.clear();
                            safe->selectedValid = false;
                            safe->p.state.state.removeProperty("chugPresetName", nullptr);
                        }
                        safe->presetStatus = "Preset deleted";
                    } else {
                        safe->presetStatus = "Delete failed";
                    }
                    safe->pushPresets();
                }
                MessageManager::callAsync([safe] { if (safe != nullptr) safe->presetDialog.reset(); });
            }), false);
    }

    void callBridge(const char* method, const var& payload) {
        if (!uiReady) return;
        webView.evaluateJavascript(
            "if(window.LilSlam2Bridge&&window.LilSlam2Bridge." + String(method) + ")"
            "window.LilSlam2Bridge." + String(method) + "(" + JSON::toString(payload, true) + ");");
    }

    void pushParams(bool force) {
        if (!uiReady) return;
        bool changed = force;
        for (size_t i = 0; i < purepreset::referenceTone.size(); ++i) {
            const float cur = p.get(purepreset::referenceTone[i].id.data());
            if (std::abs(cur - lastSentParams[i]) > 1e-5f) {
                lastSentParams[i] = cur;
                changed = true;
            }
        }
        const float curComp = p.get("comp") > 0.5f ? 1.f : 0.f;
        if (std::abs(curComp - lastSentComp) > 1e-5f) {
            lastSentComp = curComp;
            changed = true;
        }
        if (!changed) return;

        auto* obj = new DynamicObject();
        for (size_t i = 0; i < purepreset::referenceTone.size(); ++i)
            obj->setProperty(Identifier(purepreset::referenceTone[i].id.data()), lastSentParams[i]);
        obj->setProperty("comp", lastSentComp);
        callBridge("_syncParams", var(obj));
    }

    void pushPresets() {
        if (!uiReady) return;
        auto files = listPresetFiles();
        Array<var> names;
        for (const auto& f : files)
            names.add(f.getFileNameWithoutExtension());

        auto* obj = new DynamicObject();
        obj->setProperty("presets", names);
        obj->setProperty("selected", selectedPreset);
        obj->setProperty("dirty", selectedValid && !presetMatches());
        obj->setProperty("status", presetStatus);
        callBridge("_syncPresets", var(obj));
    }

    void timerCallback() override {
        if (!uiReady) return;

        double hz = 0.0;
        if (p.tuner.read(hz) && hz > 30.0 && hz < 1500.0) {
            cachedTunerHz = hz;
            tunerHoldSeconds = 0.65;
        } else if (tunerHoldSeconds > 0.0) {
            tunerHoldSeconds = std::max(0.0, tunerHoldSeconds - (1.0 / 60.0));
            if (tunerHoldSeconds <= 0.0) cachedTunerHz = 0.0;
        }

        const float inPeak = p.meterIn.load();
        const float outPeak = p.meterOut.load();
        const float rawOut = p.meterRawOut.load();
        const float gateOpen = p.gateActivity.load();
        const float clipLvl = p.clipVisualLevel.load(std::memory_order_relaxed);
        const float rms = p.visual.rms.load(std::memory_order_relaxed);
        const float low = p.visual.low.load(std::memory_order_relaxed);
        const float mid = p.visual.mid.load(std::memory_order_relaxed);
        const float high = p.visual.high.load(std::memory_order_relaxed);
        const float attack = p.visual.attack.load(std::memory_order_relaxed);

        auto toDb = [](float x) {
            return x <= 1e-6f ? -90.f : 20.f * std::log10(x);
        };

        auto* frame = new DynamicObject();
        frame->setProperty("inputPeak", inPeak);
        frame->setProperty("outputPeak", outPeak);
        frame->setProperty("rawOutputPeak", rawOut);
        frame->setProperty("inputDb", toDb(inPeak));
        frame->setProperty("outputDb", toDb(outPeak));
        frame->setProperty("inputClip", inPeak >= 1.f);
        frame->setProperty("outputClip", rawOut >= static_cast<float>(death::Engine::outputKnee));
        frame->setProperty("gateEnv", gateOpen);
        frame->setProperty("clipLevel", clipLvl);
        frame->setProperty("rms", rms);
        frame->setProperty("low", low);
        frame->setProperty("mid", mid);
        frame->setProperty("high", high);
        frame->setProperty("attack", attack);
        frame->setProperty("compGr", p.compGr.load(std::memory_order_relaxed));
        frame->setProperty("tunerHz", cachedTunerHz);

        callBridge("_nativeFrame", var(frame));
        pushParams(false);
    }
};
