#include "load_save.h"
#include "synth_constants.h"

#if JUCE_WINDOWS
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#endif

namespace {
  const std::string kFactoryBankFolder = "DayGZaxZSynthSoundBank";
  const std::string kFactoryBankConfigKey = "factory_bank";
}

void LoadSave::installFactoryBank() {
#if JUCE_WINDOWS
  File data_directory = getDataDirectory();
  json data = getConfigJson();
  bool installed = data.count(kFactoryBankConfigKey) && data[kFactoryBankConfigKey].is_string() &&
                   data[kFactoryBankConfigKey].get<std::string>() == vital::kZSynthVersion;
  if (installed && data_directory.getChildFile(kFactoryBankFolder).isDirectory())
    return;

  HMODULE module = static_cast<HMODULE>(Process::getCurrentModuleInstanceHandle());
  HRSRC resource = FindResourceW(module, L"ZSYNTH_FACTORY_BANK", MAKEINTRESOURCEW(10));
  if (resource == nullptr)
    return;

  HGLOBAL handle = LoadResource(module, resource);
  const void* bytes = handle ? LockResource(handle) : nullptr;
  DWORD size = SizeofResource(module, resource);
  if (bytes == nullptr || size == 0)
    return;

  if (data_directory.createDirectory().failed())
    return;
  if (!hasDataDirectory())
    saveDataDirectory(data_directory);

  MemoryInputStream stream(bytes, size, false);
  ZipFile zip(stream);
  if (zip.uncompressTo(data_directory, true).failed()) {
    writeErrorLog("Installing factory bank failed!");
    return;
  }

  data = getConfigJson();
  data[kFactoryBankConfigKey] = vital::kZSynthVersion;
  saveJsonToConfig(data);
#endif
}
