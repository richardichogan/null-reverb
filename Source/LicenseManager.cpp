/*
  ==============================================================================
    LicenseManager.cpp
    Handles license validation and storage.
  ==============================================================================
*/

#include "LicenseManager.h"

// CHANGE THIS TO A UNIQUE SECRET STRING
const juce::String LicenseManager::secretSalt = "NULL_INVOCATION_SECRET_2025_REVERB";

LicenseManager::LicenseManager()
{
    loadLicense();
}

bool LicenseManager::isRegistered() const
{
    return registered;
}

juce::String LicenseManager::getRegisteredEmail() const
{
    return registeredEmail;
}

bool LicenseManager::registerProduct(const juce::String& email, const juce::String& key)
{
    if (validateKey(email, key))
    {
        registered = true;
        registeredEmail = email;
        saveLicense(email, key);
        return true;
    }
    return false;
}

bool LicenseManager::validateKey(const juce::String& email, const juce::String& key)
{
    // Clean inputs
    auto cleanEmail = email.trim().toLowerCase();
    // Remove dashes and spaces from input key for comparison
    auto cleanKey = key.trim().toUpperCase().removeCharacters("- ");
    
    // Generate expected key (raw hash segment)
    auto expectedKey = generateKeyForEmail(cleanEmail).removeCharacters("-");
    
    return cleanKey == expectedKey;
}

juce::String LicenseManager::generateKeyForEmail(const juce::String& email)
{
    auto cleanEmail = email.trim().toLowerCase();
    auto data = cleanEmail + secretSalt;
    
    // Create MD5 hash
    auto hash = juce::MD5(data.toUTF8()).toHexString().toUpperCase();
    
    // Format as XXXX-XXXX-XXXX-XXXX (first 16 chars)
    juce::String formattedKey;
    for (int i = 0; i < 16; ++i)
    {
        if (i > 0 && i % 4 == 0)
            formattedKey += "-";
        formattedKey += hash[i];
    }
    
    return formattedKey;
}

void LicenseManager::loadLicense()
{
    // On macOS, userApplicationDataDirectory is ~/Library
    // So we create: ~/Library/Application Support/Null-Invocation/NullReverb/
    auto appDataDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Application Support")
        .getChildFile("Null-Invocation")
        .getChildFile("NullReverb");
        
    auto licenseFile = appDataDir.getChildFile("license.dat");
    
    if (licenseFile.existsAsFile())
    {
        juce::StringArray lines;
        licenseFile.readLines(lines);
        
        if (lines.size() >= 2)
        {
            auto email = lines[0];
            auto key = lines[1];
            
            if (validateKey(email, key))
            {
                registered = true;
                registeredEmail = email;
            }
        }
    }
}

void LicenseManager::saveLicense(const juce::String& email, const juce::String& key)
{
    // On macOS, userApplicationDataDirectory is ~/Library
    // So we create: ~/Library/Application Support/Null-Invocation/NullReverb/
    auto appDataDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Application Support")
        .getChildFile("Null-Invocation")
        .getChildFile("NullReverb");
        
    appDataDir.createDirectory();
    
    auto licenseFile = appDataDir.getChildFile("license.dat");
    licenseFile.replaceWithText(email + "\n" + key);
}
