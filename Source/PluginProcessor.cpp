#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

OblakoZvukaAudioProcessor::OblakoZvukaAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
}

OblakoZvukaAudioProcessor::~OblakoZvukaAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout OblakoZvukaAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("lowCut", "Low Cut", 20.0f, 300.0f, 40.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("air",    "Air",     -6.0f,  12.0f,  1.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("comp",   "Comp",     0.0f, 100.0f, 20.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("drive",  "Drive",    0.0f, 100.0f, 15.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("width",  "Width",    0.0f, 200.0f, 100.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("delay",  "Delay",    0.0f, 100.0f, 10.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("reverb", "Reverb",   0.0f, 100.0f, 15.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("mix",    "Mix",      0.0f, 100.0f, 100.0f));

    return { params.begin(), params.end() };
}

void OblakoZvukaAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32> (samplesPerBlock), 2 };

    lowCutFilter.prepare (spec);
    airFilter.prepare (spec);
    compressor.prepare (spec);
    compressor.setAttack (15.0f);
    compressor.setRelease (120.0f);

    juce::dsp::ProcessSpec monoSpec { sampleRate, static_cast<juce::uint32> (samplesPerBlock), 1 };
    delayLineL.prepare (monoSpec);
    delayLineR.prepare (monoSpec);
    delayLineL.reset();
    delayLineR.reset();

    reverb.setSampleRate (sampleRate);
    dryBuffer.setSize (2, samplesPerBlock);
}

void OblakoZvukaAudioProcessor::releaseResources() {}

bool OblakoZvukaAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

void OblakoZvukaAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    // Save dry signal
    dryBuffer.setSize (2, numSamples, false, false, true);
    dryBuffer.copyFrom (0, 0, buffer, 0, 0, numSamples);
    dryBuffer.copyFrom (1, 0, buffer, 1, 0, numSamples);

    const float lowCutHz = apvts.getRawParameterValue ("lowCut")->load();
    const float airDb    = apvts.getRawParameterValue ("air")->load();
    const float compPct  = apvts.getRawParameterValue ("comp")->load() / 100.0f;
    const float drivePct = apvts.getRawParameterValue ("drive")->load() / 100.0f;
    const float widthVal = apvts.getRawParameterValue ("width")->load() / 100.0f;
    const float delayPct = apvts.getRawParameterValue ("delay")->load() / 100.0f;
    const float revPct   = apvts.getRawParameterValue ("reverb")->load() / 100.0f;
    const float mixPct   = apvts.getRawParameterValue ("mix")->load() / 100.0f;

    // 1. Low-Cut & Air EQ
    *lowCutFilter.state = *juce::dsp::IIR::Coefficients<float>::makeHighPass (currentSampleRate, lowCutHz);
    *airFilter.state    = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (currentSampleRate, 8000.0f, 0.707f, juce::Decibels::decibelsToGain (airDb));

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);
    lowCutFilter.process (context);
    airFilter.process (context);

    // 2. Compressor
    if (compPct > 0.01f)
    {
        compressor.setThreshold (-6.0f - compPct * 24.0f);
        compressor.setRatio (1.0f + compPct * 7.0f);
        compressor.process (context);
    }

    // 3. Tube Drive + Stereo Width + Delay
    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    const float driveGain = 1.0f + drivePct * 5.0f;
    const float delaySamplesL = static_cast<float> (currentSampleRate * 0.25);
    const float delaySamplesR = static_cast<float> (currentSampleRate * 0.375);

    for (int i = 0; i < numSamples; ++i)
    {
        float l = left[i];
        float r = right[i];

        if (drivePct > 0.01f)
        {
            l = std::tanh (l * driveGain) / std::tanh (driveGain);
            r = std::tanh (r * driveGain) / std::tanh (driveGain);
        }

        const float mid  = 0.5f * (l + r);
        const float side = 0.5f * (l - r) * widthVal;
        l = mid + side;
        r = mid - side;

        if (delayPct > 0.01f)
        {
            const float dL = delayLineL.popSample (0, delaySamplesL);
            const float dR = delayLineR.popSample (0, delaySamplesR);
            delayLineL.pushSample (0, l + dL * 0.35f);
            delayLineR.pushSample (0, r + dR * 0.35f);
            l += dL * delayPct * 0.5f;
            r += dR * delayPct * 0.5f;
        }

        left[i]  = l;
        right[i] = r;
    }

    // 4. Reverb
    if (revPct > 0.01f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.45f + revPct * 0.45f;
        rp.damping  = 0.4f;
        rp.wetLevel = revPct * 0.5f;
        rp.dryLevel = 1.0f - revPct * 0.2f;
        rp.width    = 1.0f;
        reverb.setParameters (rp);
        reverb.processStereo (left, right, numSamples);
    }

    // 5. Dry/Wet Mix
    const auto* dryL = dryBuffer.getReadPointer (0);
    const auto* dryR = dryBuffer.getReadPointer (1);
    for (int i = 0; i < numSamples; ++i)
    {
        left[i]  = dryL[i] * (1.0f - mixPct) + left[i]  * mixPct;
        right[i] = dryR[i] * (1.0f - mixPct) + right[i] * mixPct;
    }
}

juce::AudioProcessorEditor* OblakoZvukaAudioProcessor::createEditor()
{
    return new OblakoZvukaAudioProcessorEditor (*this);
}

void OblakoZvukaAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void OblakoZvukaAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OblakoZvukaAudioProcessor();
}
