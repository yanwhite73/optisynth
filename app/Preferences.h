#pragma once
#include <JuceHeader.h>

namespace optisynth {
class Preferences {
public:
    explicit Preferences(const juce::File& file):properties(file,options()){}
    juce::String text(const juce::String& key,const juce::String& fallback={}) const {return properties.getValue(key,fallback);}
    double number(const juce::String& key,double fallback) const {return properties.getDoubleValue(key,fallback);}
    bool flag(const juce::String& key,bool fallback) const {return properties.getBoolValue(key,fallback);}
    juce::StringArray list(const juce::String& key) const {juce::StringArray a;a.addLines(properties.getValue(key));a.removeEmptyStrings();return a;}
    template<typename T> void set(const juce::String& key,const T& value){properties.setValue(key,juce::var(value));}
    void setList(const juce::String& key,const juce::StringArray& values){properties.setValue(key,values.joinIntoString("\n"));}
    juce::File file() const {return properties.getFile();}
private:
    static juce::PropertiesFile::Options options(){juce::PropertiesFile::Options o;o.millisecondsBeforeSaving=0;o.storageFormat=juce::PropertiesFile::storeAsXML;return o;}
    mutable juce::PropertiesFile properties;
};
}
