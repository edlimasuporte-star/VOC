#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/EqSettings.h"

#include <array>
#include <memory>
#include <vector>

namespace voc::dsp { class EqFx; class EqAnalyzerTap; }

namespace voc::ui
{
/**
    Editor do EQ paramétrico (8 bandas), no fluxo "clique na curva":
    - Passar o mouse sobre a curva mostra um ponto fantasma; clicar cria uma banda ali (e já arrasta).
      Duplo clique no vazio cria uma banda com o ganho daquele ponto. Abaixo de 30 Hz nasce Low Cut, acima de 16 kHz High Cut.
    - Arrastar um ponto: frequência e ganho (cortes, notch e band pass: vertical = Q). Shift = ajuste fino.
    - Roda sobre o ponto: Q · Cmd/Ctrl + roda: faixa dinâmica. Duplo clique no ponto: ganho 0 dB.
    - Botão direito no ponto: formato, inclinação, atuação (Stereo/Mid/Side/Left/Right), dinâmico, remover.
      Alt + clique ou Delete: remove a banda.
    - Painel da banda selecionada embaixo (formato, inclinação, atuação, FREQ, GAIN, Q, DYN, THRESHOLD) e OUTPUT.
    - Analisador de espectro (antes = sombra, depois = linha) e teclado de piano alinhado às frequências.
    Lê e escreve direto nos parâmetros (com gestos de automação para o DAW). live = nullptr: sem analisador.
*/
class EqGraph final : public juce::Component, private juce::Timer
{
public:
    explicit EqGraph (juce::AudioProcessorValueTreeState&, const juce::String& prefix = {}, const dsp::EqFx* live = nullptr);
    ~EqGraph() override;

    void setAccent (juce::Colour);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    /** Cria uma banda (primeira livre) em hz com o ganho dado; devolve o índice ou -1 se as 8 estiverem em uso. */
    int addBandAt (float hz, float gainDb);
    void removeBand (int band);
    void selectBand (int band);
    /** Rele os parametros na hora (ao abrir a aba). */
    void refreshNow();
    int getSelectedBand() const noexcept { return selected; }

    static constexpr float minHz = 10.0f, maxHz = 30000.0f;

    class BandPanel;

private:
    struct Spectrum
    {
        static constexpr int order = 12, size = 1 << order;
        juce::dsp::FFT fft { order };
        juce::dsp::WindowingFunction<float> window { (size_t) size, juce::dsp::WindowingFunction<float>::hann, false };
        std::vector<float> data = std::vector<float> ((size_t) size * 2, 0.0f);
        std::vector<float> db = std::vector<float> ((size_t) size / 2 + 1, -120.0f);
        void update (const dsp::EqAnalyzerTap&);
        float levelAt (float hzLo, float hzHi, double sampleRate) const;
    };

    void timerCallback() override;
    EqSettings readSettings() const;

    juce::Rectangle<float> plotArea() const;
    juce::Rectangle<float> pianoArea() const;
    juce::Rectangle<float> rangeButtonArea() const;
    float xForFreq (float hz) const;
    float freqForX (float x) const;
    float yForDb (float db) const;
    float dbForY (float y) const;
    double displayRate() const;

    /** Índice da banda sob o ponto (-1 = nenhuma). */
    int bandAt (juce::Point<float>) const;
    juce::Point<float> handlePos (int band) const;
    float curveDbAt (float hz) const;
    void showBandMenu (int band);

    juce::String pid (int band, int field) const;
    juce::RangedAudioParameter* p (const juce::String& id) const { return state.getParameter (id); }
    float raw (const juce::String& id) const { return state.getRawParameterValue (id)->load(); }
    void setParam (const juce::String& id, float value);
    void setParamGesture (const juce::String& id, float value);

    juce::AudioProcessorValueTreeState& state;
    const juce::String prefix;
    const dsp::EqFx* live;
    juce::Colour accent { 0xffe8a24a };
    EqSettings last;
    float rangeDb = 18.0f;
    int selected = -1, hover = -1, dragging = -1;
    bool ghost = false;
    juce::Point<float> ghostPos, mousePos { -1.0f, -1.0f };
    juce::Point<float> dragStart;
    float dragStartQ = 1.0f;
    Spectrum pre, post;
    std::uint32_t lastTapPos = 0;
    std::unique_ptr<BandPanel> panel;
};

} // namespace voc::ui
