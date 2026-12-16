#pragma once

//==============================================================================
/** Each spec's current value, found once so the audio thread reads it with no lookup or allocation. */
class ParameterValues
{
public:
    ParameterValues (juce::AudioProcessorValueTreeState& state, std::span<const ParameterSpecs::Spec* const> specsToRead);

    /** One of the specs given, in its real units. */
    float valueOf (const ParameterSpecs::Spec& spec) const noexcept;

private:
    std::span<const ParameterSpecs::Spec* const> specs;
    std::vector<const std::atomic<float>*> values;
};
