#pragma once

#include <Arduino.h>
#include <FS.h>
#include <vector>
#include <ESP32IRPulseKit.h>

class IRService {
public:
    IRService();
    bool begin();
    void poll();
    void handleCommand(const String& line, Print& output);
    bool ready() const { return _ready; }
    bool learning() const { return _learning; }
    bool captureFinished() const { return _captureFinished; }
    bool lastCaptureSucceeded() const { return _lastCaptureSucceeded; }
    String lastCaptureLabel() const { return _lastCaptureLabel; }
    void beginScreenLearn(const String& remote);
    void cancelScreenLearn();
    String nextRemoteName();
    void listSavedRemotes(std::vector<String>& items);
    void listSavedButtons(const String& remote, std::vector<String>& items);
    void listDatabaseCodes(std::vector<String>& items);
    void listUniversalBrands(std::vector<String>& items, size_t offset = 0,
                             size_t limit = 32, bool* hasMore = nullptr, char initial = '\0');
    void listUniversalCategories(const String& brand, std::vector<String>& items,
                                 size_t offset = 0, size_t limit = 32, bool* hasMore = nullptr);
    void listUniversalFiles(const String& brand, const String& category, std::vector<String>& items,
                            size_t offset = 0, size_t limit = 32, bool* hasMore = nullptr);
    void listUniversalButtons(const String& csvPath, std::vector<String>& items,
                              size_t offset = 0, size_t limit = 32, bool* hasMore = nullptr);
    bool sendUniversalButton(const String& csvPath, size_t rowIndex);
    bool addUniversalShortcut(const String& csvPath, size_t rowIndex, const String& label);
    bool addCustomShortcut(const String& remote, const String& button);
    void listCopyBrands(std::vector<String>& items);
    bool beginCopyBrand(const String& brand);
    bool beginCopyCapture(const String& button);
    bool identifyCopiedRemote(String& modelPath, uint8_t& matchedButtons);
    bool addCopiedModelShortcuts(const String& modelPath);
    String copiedRemoteName() const { return _copyRemote; }
    void listShortcuts(std::vector<String>& items);
    bool sendShortcut(size_t index);
    void listScripts(std::vector<String>& items);
    bool sendSavedButton(const String& remote, const String& button);
    bool sendDatabaseCode(const String& path);
    bool runSavedScript(const String& name);

private:
    esp32irpk::IRReceiver<> _rx;
    esp32irpk::IRSender _tx;
    bool _ready = false;
    bool _learning = false;
    bool _captureFinished = false;
    bool _lastCaptureSucceeded = false;
    String _lastCaptureLabel;
    String _learnRemote;
    String _learnButton;
    String _scriptPath;
    File _scriptWriter;
    struct CopyCapture { uint16_t protocol = 0; uint16_t bitLength = 0; uint64_t bits = 0; };
    bool _copyActive = false;
    String _copyBrand;
    String _copyRemote;
    std::vector<CopyCapture> _copyCaptures;

    static String safeName(const String& value);
    static String remotePath(const String& remote);
    static String buttonPath(const String& remote, const String& button);
    static String scriptPath(const String& name);
    bool ensureRemote(const String& remote);
    bool saveCapture(const esp32irpk::IRReceiveResult<>& result, const String& remote,
                     const String& button);
    bool loadAndSend(const String& remote, const String& button, Print& output);
    bool loadAndSendPath(const String& path, Print& output);
    bool copyButton(const String& sourceRemote, const String& sourceButton,
                    const String& destinationRemote, const String& destinationButton);
    void listRemotes(Print& output);
    void runScript(const String& name, Print& output);
    void printHelp(Print& output);
};
