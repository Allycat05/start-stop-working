#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

//==============================================================================

AcidSequencerAudioProcessor::AcidSequencerAudioProcessor()
// #ifndef JucePlugin_PreferredChannelConfigurations
//     : AudioProcessor (BusesProperties()
//         #if ! JucePlugin_IsMidiEffect
//             #if ! JucePlugin_IsSynth
//                 .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
//             #endif
//             .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
//         #endif
//       )
// #else
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
// #endif
    , apvts(*this, nullptr, "PARAMETERS", createParameters())
{
        for (int i = 0; i < 8; ++i)
            stepOn[i] = true;   // All steps ON at startup
}

AcidSequencerAudioProcessor::~AcidSequencerAudioProcessor()
{
}

//==============================================================================

const juce::String AcidSequencerAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

//

bool AcidSequencerAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool AcidSequencerAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool AcidSequencerAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double AcidSequencerAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int AcidSequencerAudioProcessor::getNumPrograms()
{
    return 1;
}

int AcidSequencerAudioProcessor::getCurrentProgram()
{
    return 0;
}

void AcidSequencerAudioProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused(index);
}

const juce::String AcidSequencerAudioProcessor::getProgramName (int index)
{
    juce::ignoreUnused(index);
    return {};
}

void AcidSequencerAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

//==============================================================================

void AcidSequencerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (samplesPerBlock);
    
    // Initialize step arrays
    for (int i = 0; i < 8; ++i)
    {
        stepVolume[i] = 0.5f;
        stepPitch[i]  = 0.5f;
        stepCutoff[i] = 0.5f;
        stepResonance[i] = 0.0f;
        stepDistortion[i] = 0.0f;
        stepPortamento[i] = 0.0f;
    }
    
    //SamplesPerStep from  tempo
    double bpm = *apvts.getRawParameterValue("rate");
    double beatsPerSecond = bpm / 60.0;
    double stepsPerSecond = beatsPerSecond * 4.0; // 4 steps per beat (16th notes)
    samplesPerStep = sampleRate / stepsPerSecond;
    sampleCounter = 0.0;
    
    //Cutoff
    if (currentCutoff <= 0.0f)
        currentCutoff = 1000.0f;
    
    //Compressor
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = samplesPerBlock;
    spec.numChannels = getTotalNumOutputChannels();
    
    compressor.prepare(spec);

    compressor.setThreshold(-18.0f);
    compressor.setRatio(5.0f);
    compressor.setAttack(5.0f);
    compressor.setRelease(50.0f);
    
}

void AcidSequencerAudioProcessor::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool AcidSequencerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}
#endif

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout AcidSequencerAudioProcessor::createParameters()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    
    constexpr int VERSION = 1;
    
    // Row 1: Waveform and Rate 
    
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            ParameterID("waveform", VERSION), "Waveform", juce::StringArray("Sine", "Square", "Saw"), 0));
    
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            ParameterID("rate", VERSION), "Rate", 80.0f, 240.0f, 140.0f));
    
    // Row 2: FX
    
    for (int i = 0; i < 8; ++i)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            ParameterID("cutoff" + std::to_string(i), VERSION),"Cutoff" + std::to_string(i + 1), 200, 20000, 200));
    }
    
    for (int i = 0; i < 8; ++i)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
           ParameterID("distortion" + std::to_string(i), VERSION),"Distortion" + std::to_string(i + 1), 0.1, 1.0, 0.1));
    }
    
    for (int i = 0; i < 8; ++i)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
                                                                     ParameterID("portamento" + std::to_string(i), VERSION),"Portamento" + std::to_string(i + 1), 0.0, 1.0, 0.0));
    }
    for (int i = 0; i < 8; ++i)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
                                                                     ParameterID("resonance" + std::to_string(i), VERSION),"Resonance" + std::to_string(i + 1), 0.1, 0.9, 0.1));
    }
    
    // Row 3: ADSR and others

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
                                                                     ParameterID("attack", VERSION), "Attack", 0.1f, 1.0f, 0.1f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
                                                                     ParameterID("decay", VERSION), "Decay", 0.0f, 1.0f, 0.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
                                                                     ParameterID("sustain", VERSION), "Sustain", 0.0f, 1.0f, 0.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
                                                                     ParameterID("release", VERSION), "Release", 0.0f, 1.0f, 0.0f));
    
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
                                                                     ParameterID("transpose", VERSION), "Transpose", 0.0f, 1.0f, 0.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
                                                                     ParameterID("delay", VERSION), "Delay", 0.0f, 1.0f, 0.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
                                                                     ParameterID("reverb", VERSION), "Reverb", 0.0f, 1.0f, 0.0f));
    
    // Row 4: System features
    
    for (int i = 0; i < 8; ++i)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
                                                                     ParameterID("stepVolume" + std::to_string(i), VERSION),"Step Volume " + std::to_string(i + 1), 0.0f, 1.0f, 1.0f));
    }
    
    for (int i = 0; i < 8; ++i)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
                                                                     ParameterID("stepPitch" + std::to_string(i), VERSION), "Step Pitch " + std::to_string(i + 1), 36.0f, 84.0f, 60.0f));
    }
    
       params.push_back(std::make_unique<juce::AudioParameterBool>(
                                                                   ParameterID("clear", VERSION), "Clear", false));

       params.push_back(std::make_unique<juce::AudioParameterBool>(
                                                                   ParameterID("startstop", VERSION), "Start/Stop", true));

       params.push_back(std::make_unique<juce::AudioParameterBool>(
                                                                   ParameterID("randomiser", VERSION), "Randomiser", false));

       params.push_back(std::make_unique<juce::AudioParameterBool>(
                                                                   ParameterID("save", VERSION), "Save", false));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
                                                                     ParameterID("masterVolume", VERSION), "Master Volume", 0.0f, 1.0f, 0.5f));
    // Step logic:
    
    for (int i = 0; i < 8; ++i)
    {
        params.push_back(std::make_unique<juce::AudioParameterBool>(
                                                                    ParameterID("stepOn" + std::to_string(i), VERSION),  "Step " + std::to_string(i) + " On",  true ));
    }
    
    return { params.begin(), params.end() };
}

//==============================================================================
void AcidSequencerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused(midiMessages);
    
    auto numChannels = buffer.getNumChannels();
    auto numSamples = buffer.getNumSamples();
    
    constexpr double twoPi = 2.0 * juce::MathConstants<double>::pi;
    
    const double tempo = 120; // Hardcoded tempo (temporary- will chnage to DAW controlled tempo)
    samplesPerStep = (60 / tempo) * getSampleRate();
    
    //Waveforms
    int waveValue = *apvts.getRawParameterValue("waveform");
    DBG(waveValue);
    
    //Start/Stop
    bool startstopParam = *apvts.getRawParameterValue("startstop");
    isPlaying = startstopParam;
    
    //Gain smoothing
    static float smoothedGain = 0.0f;
    
    for (int i = 0; i < numSamples; ++i)
    {
        float sample = lastSample;

        if (!isPlaying)
        {
            for (int ch = 0; ch < numChannels; ++ch)
                buffer.setSample(ch, i, sample);

            continue;
        }
        
        if (waveValue == 0) //sine
        {
            sample = std::sin(phasePos) * 0.4f;
        }
        else if (waveValue == 1) //square
        {
            sample = (phasePos < juce::MathConstants<float>::pi ? 1 : -1) * 0.3f;
        }
        else if (waveValue == 2) //saw
        {
            sample = (phasePos * 2 - 1) * 0.7f;
        }
        
        smoothedGain += 0.002f * (gain - smoothedGain);
        sample *= smoothedGain;
        
        // Cutoff smoothing
        currentCutoff += 0.002f * (targetCutoff - currentCutoff);
        
        float omega = 2.0f * juce::MathConstants<float>::pi * currentCutoff / getSampleRate();
        float g = omega / (omega + 1.0f);
        z1 += g * (sample - z1);
        z2 += g * (z1 - z2);
        sample = z2;
        
        //Compressor
        float detector = std::fabs(sample);
        compEnv += 0.01f * (detector - compEnv);
        
        if (compEnv > compThreshold)
            sample *= compThreshold / compEnv;
        
        // Soft saturation
        sample = std::tanh(sample * 1.5f);
        
        // Phase pos and inc
        phasePos += phaseInc;
        if(phasePos >= twoPi)
            phasePos -= twoPi;
        
        // Sequencer Logic
        sampleCounter++;
        if (sampleCounter >= samplesPerStep)
        {
            float pitch  = *apvts.getRawParameterValue("stepPitch" + std::to_string(currentStep));
            float volume = *apvts.getRawParameterValue("stepVolume" + std::to_string(currentStep));
            bool stepOn  = *apvts.getRawParameterValue("stepOn" + std::to_string(currentStep));
            
            if (stepOn)
            {
                
                //Oscillator
                float frequency = juce::MidiMessage::getMidiNoteInHertz((int)pitch);
                phaseInc = frequency * twoPi / getSampleRate();
                
                gain = volume;
                
                //-12dB Cutoff
                float rawCutoff = *apvts.getRawParameterValue("cutoff" + std::to_string(currentStep));
                
                float minHz = 200.0f;
                float maxHz = 20000.0f;
                float norm = (rawCutoff - minHz) / (maxHz - minHz);
                norm = juce::jlimit(0.0f, 1.0f, norm);
                
                targetCutoff = minHz * std::pow(maxHz / minHz, norm);
                
                //Distortion
                //Portamento
                //Resonance
                
            }
                      else
                      {
                          gain = 0.0f;
                      }
            
                      lastSample = sample;
                
                      sampleCounter = 0;
                      currentStep++;
                      
                      if (currentStep == 8)
                          currentStep = 0;
                  }
                  
                  for (int ch = 0; ch < numChannels; ++ch)
                  {
                      buffer.setSample(ch, i, sample);
                  }
              }
          }
    
    //==============================================================================
    
    void AcidSequencerAudioProcessor::clearSequence()
    {
        for (int i = 0; i < 8; i++)
        {
            stepVolume[i]     = 0.0f;
            stepPitch[i]      = 0.0f;
            stepCutoff[i]     = 0.0;
            stepResonance[i]  = 0.0;
            stepDistortion[i] = 0.0;
            stepPortamento[i] = 0.0;
        }
    }
    
    void AcidSequencerAudioProcessor::randomiseSequence()
    {
        for (int i = 0; i < 8; i++)
        {
            stepVolume[i]     = juce::Random::getSystemRandom().nextFloat();
            stepPitch[i]      = juce::Random::getSystemRandom().nextFloat();
            stepCutoff[i]     = juce::Random::getSystemRandom().nextFloat();
            stepResonance[i]  = juce::Random::getSystemRandom().nextFloat();
            stepDistortion[i] = juce::Random::getSystemRandom().nextFloat();
            stepPortamento[i] = juce::Random::getSystemRandom().nextFloat();
        }
    }
    
    void AcidSequencerAudioProcessor::saveSequence()
    {
        //save parameter values to preset
    }
    
    //==============================================================================
    
    bool AcidSequencerAudioProcessor::hasEditor() const
    {
        return true;
    }
    
    juce::AudioProcessorEditor* AcidSequencerAudioProcessor::createEditor()
    {
        return new AcidSequencerAudioProcessorEditor (*this);
    }
    
    //==============================================================================
    
    void AcidSequencerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
    {
        juce::ignoreUnused(destData);
    }
    
    void AcidSequencerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
    {
        juce::ignoreUnused(data, sizeInBytes);
    }
    
    //==============================================================================
    
    juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
    {
        return new AcidSequencerAudioProcessor();
    }
