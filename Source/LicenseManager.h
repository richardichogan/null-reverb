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
    
    // Returns true if the product is currently registered
    bool isRegistered() const;
    
    // Attempts to register with the given email and key
    // Returns true if successful
    bool registerProduct(const juce::String& email, const juce::String& key);
    
    // Returns the registered email if valid
    juce::String getRegisteredEmail() const;
    
    // Generates a key for a given email (Developer tool)
    // In a real scenario, this logic would only exist on your server/keygen
    static juce::String generateKeyForEmail(const juce::String& email);

private:
    bool registered = false;
    juce::String registeredEmail;
    
    // Secret salt for key generation - CHANGE THIS FOR PRODUCTION
    static const juce::String secretSalt;
    
    void loadLicense();
    void saveLicense(const juce::String& email, const juce::String& key);
    bool validateKey(const juce::String& email, const juce::String& key);
};
