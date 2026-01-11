/*
  ==============================================================================
    LicenseManager.h
    Handles license validation and storage.
  ==============================================================================
*/

#pragma once
#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>

class LicenseManager
{
public:
    LicenseManager();
    
    bool isRegistered() const;
    juce::String getRegisteredEmail() const;
    bool registerProduct(const juce::String& email, const juce::String& key);
    
    // For testing/debugging
    static juce::String generateKeyForEmail(const juce::String& email);
    
private:
    bool registered = false;
    juce::String registeredEmail;
    
    static const juce::String secretSalt;
    
    bool validateKey(const juce::String& email, const juce::String& key);
    void loadLicense();
    void saveLicense(const juce::String& email, const juce::String& key);
};
