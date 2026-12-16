ParameterValues::ParameterValues (juce::AudioProcessorValueTreeState& state, std::span<const ParameterSpecs::Spec* const> specsToRead)
    : specs (specsToRead)
{
    for (const auto* spec : specs)
    {
        values.push_back (state.getRawParameterValue (spec->id));
        jassert (values.back() != nullptr);
    }
}

float ParameterValues::valueOf (const ParameterSpecs::Spec& spec) const noexcept
{
    const auto index = static_cast<size_t> (std::ranges::find (specs, &spec) - specs.begin());
    jassert (index < values.size());
    return values[index]->load();
}
