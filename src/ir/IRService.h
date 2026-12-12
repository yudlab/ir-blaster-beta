#pragma once

#include <Arduino.h>
#include <FS.h>
#include <vector>
#include <functional>
#include <ESP32IRPulseKit.h>
#include "IRDatabase.h"

// Raw IR capture and replay. Each operation advances from poll().
class IRService {
public:
    IRService();
    bool begin();
    void poll();
    bool ready() const { return _ready; }
    bool taskActive() const { return _recording || _replaying; }

    bool beginRecording(bool multiple);
    bool captureNext();
    void finishRecording();
    bool captureFinished() const { return _captureFinished; }
    bool captureSucceeded() const { return _captureSucceeded; }
    const String& recordingName() const { return _recordingName; }
    unsigned capturedCount() const { return _capturedCount; }

    void listRecordings(std::vector<String>& items, size_t offset,
                        size_t limit, bool* hasMore);
    bool beginReplay(const String& name);
    bool beginReplayPath(const String& path);
    bool beginDatabaseReplay(const IRDbCommand& command);
    static bool isRecording(const String& path);
    void listFiles(const String& folder, bool database, std::vector<String>& items,
                   size_t offset, size_t limit, bool& more, const std::function<void()>& progress={});
    void listBrands(const String& folder, char letter, std::vector<String>& items,
                    size_t offset, size_t limit, bool& more, const std::function<void()>& progress={});
    void invalidateBrandIndex();
    void listBrandLetters(const String& folder, std::vector<String>& items, const std::function<void()>& progress={});
    const String& replayError() const { return _replayError; }
    bool replayFinished() const { return _replayFinished; }
    bool replaySucceeded() const { return _replaySucceeded; }
    unsigned replayedCount() const { return _replayedCount; }
    void cancel();

private:
    esp32irpk::IRReceiver<> _rx;
    esp32irpk::IRSender _tx;
    bool _ready = false;

    bool _recording = false;
    bool _multiple = false;
    bool _learning = false;
    bool _captureFinished = false;
    bool _captureSucceeded = false;
    String _recordingName;
    String _capturePath;
    unsigned _capturedCount = 0;

    bool _replaying = false;
    bool _replaySequence = false;
    bool _replayDatabase = false;
    bool _toggle = false;
    IRDbCommand _dbCommand;
    String _replayError;
    bool _replayFinished = false;
    bool _replaySucceeded = false;
    String _replayPath;
    unsigned _replayedCount = 0;
    uint32_t _nextReplayAt = 0;

    // Bounded cache: never retain an entire database or CSV tree in RAM.
    String _brandIndexRoot;
    std::vector<String> _brandIndex;
    uint32_t _brandLettersMask=0;
    bool _brandIndexValid=false, _brandIndexComplete=false;
    bool ensureBrandIndex(const String& folder,const std::function<void()>& progress);
    bool ensureStorage();
    String nextRecordingName(bool multiple);
    bool saveCapture(const esp32irpk::IRReceiveResult<>& result, const String& path);
    bool sendFile(const String& path);
    void pollCapture();
    void pollReplay();
    void finishReplay(bool succeeded);
};
