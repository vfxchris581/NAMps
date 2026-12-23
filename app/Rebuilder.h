// The Rebuild page: capture in, editable amplifier out.
#pragma once
#include "Look.h"
#include "Processor.h"
#include "Rebuild.h"
// Owned by the processor, so closing the window does not stop a search. Runs on its own thread, never on the audio thread.
struct RebuildJob : juce::Thread {
    RebuildJob() : juce::Thread("Rebuild") {} ~RebuildJob() override { stop(); }
    void start(const juce::MemoryBlock& capture, const juce::String& name, gcl::recon::Options); void stop(); void run() override;
    std::shared_ptr<const gcl::recon::Outcome> result() const { const juce::ScopedLock l(lock); return out; } juce::String message() const { const juce::ScopedLock l(lock); return text; } float done() const { return progress.done; }
    void put(gcl::recon::Outcome o, const juce::String& n) { const juce::ScopedLock l(lock); out = std::make_shared<const gcl::recon::Outcome>(std::move(o)); name = n; ++serial; }
    juce::String name; std::atomic<int> serial { 0 };
private:
    juce::MemoryBlock file; gcl::recon::Options opt; gcl::recon::Progress progress; juce::CriticalSection lock; std::shared_ptr<const gcl::recon::Outcome> out; juce::String text;
};
class RebuildPage : public juce::Component, private juce::Timer {
public:
    explicit RebuildPage(Processor&); void paint(juce::Graphics&) override; void resized() override; void visibilityChanged() override; void sync(); void choose(int design); void use();
    juce::TextButton load { "Choose a NAM capture" }, go { "Rebuild it as a circuit" }, useB { "Use this amp" }, hearNam { "Hear the capture" }, hearAmp { "Hear the rebuilt amp" }, save { "Save amp" }, close { "Done" }; std::function<void()> onClose, onUsed; int chosen = 0;
private:
    void timerCallback() override { sync(); } Processor& proc; juce::ComboBox kind, effort; int seen = -1; juce::String note; std::unique_ptr<juce::FileChooser> chooser; juce::Rectangle<int> row(int) const, chart(int) const; void mouseDown(const juce::MouseEvent&) override; void draw(juce::Graphics&, int);
    struct Parts : juce::ListBoxModel { std::vector<gcl::recon::PartReport> v; int getNumRows() override { return (int) v.size(); } void paintListBoxItem(int, juce::Graphics&, int, int, bool) override; } parts; juce::ListBox list { {}, &parts };
};
