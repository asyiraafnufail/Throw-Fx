#include "OfflineRenderer.h"

#include <memory>

namespace
{
    constexpr int kDebounceMs = 250;
    constexpr double kRenderTailSeconds = 4.0;
}

OfflineRenderer::OfflineRenderer()
    : juce::Thread ("ThrowFX Offline Renderer")
{
    startThread();
}

OfflineRenderer::~OfflineRenderer()
{
    cancelCurrentJob.store (true, std::memory_order_release);
    signalThreadShouldExit();
    notify();
    stopThread (4000);
}

void OfflineRenderer::requestRender (const juce::AudioBuffer<float>& inputSlice,
                                     double sampleRate,
                                     const FXParameters& params)
{
    if (inputSlice.getNumSamples() <= 0)
        return;

    const auto nextGen = jobGeneration.fetch_add (1, std::memory_order_acq_rel) + 1;

    {
        const juce::ScopedLock sl (jobLock);
        pendingJob.inputSlice.makeCopyOf (inputSlice);
        pendingJob.sampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
        pendingJob.params = params;
        pendingJob.generation = nextGen;
    }

    cancelCurrentJob.store (true, std::memory_order_release);
    hasPendingJob.store (true, std::memory_order_release);
    status.store (Status::Rendering, std::memory_order_release);
    notify();
}

void OfflineRenderer::markCurrentFileDragged() noexcept
{
    needsNewFilename.store (true, std::memory_order_release);
}

juce::File OfflineRenderer::getReadyFile() const
{
    const juce::ScopedLock sl (resultLock);
    return readyFile;
}

bool OfflineRenderer::copyRenderedAudio (juce::AudioBuffer<float>& dest, double& outSampleRate) const
{
    const juce::ScopedLock sl (resultLock);
    if (renderedAudio.getNumSamples() <= 0)
        return false;

    dest.makeCopyOf (renderedAudio);
    outSampleRate = renderedSampleRate;
    return true;
}

juce::File OfflineRenderer::getBounceDirectory()
{
    auto docs = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    auto dir = docs.getChildFile ("ThrowFX_Bounces");
    if (! dir.exists())
        dir.createDirectory();
    return dir;
}

juce::File OfflineRenderer::getOrCreateTargetFile()
{
    auto dir = getBounceDirectory();

    const juce::ScopedLock sl (resultLock);
    if (activeFile == juce::File() || needsNewFilename.exchange (false, std::memory_order_acq_rel))
    {
        const auto now = juce::Time::getCurrentTime();
        const auto stamp = now.formatted ("%Y%m%d_%H%M%S");
        const auto count = fileCounter.fetch_add (1, std::memory_order_acq_rel) + 1;
        activeFile = dir.getChildFile ("ThrowFX_" + stamp + "_" + juce::String (count) + ".wav");
    }

    return activeFile;
}

bool OfflineRenderer::writeWav32Float (const juce::File& targetFile,
                                       const juce::AudioBuffer<float>& audio,
                                       double sampleRate) const
{
    if (audio.getNumSamples() <= 0 || audio.getNumChannels() <= 0)
        return false;

    auto tmpFile = targetFile.getSiblingFile (targetFile.getFileName() + ".tmp");
    if (tmpFile.existsAsFile())
        tmpFile.deleteFile();

    std::unique_ptr<juce::FileOutputStream> fileStream (tmpFile.createOutputStream());
    if (fileStream == nullptr || ! fileStream->openedOk())
        return false;

    juce::WavAudioFormat wavFormat;
    const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    std::unique_ptr<juce::OutputStream> baseStream (std::move (fileStream));
    const auto options = juce::AudioFormatWriterOptions{}
                             .withSampleRate (safeRate)
                             .withNumChannels (audio.getNumChannels())
                             .withBitsPerSample (32)
                             .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);

    auto writer = wavFormat.createWriterFor (baseStream, options);
    if (writer == nullptr)
        return false;

    const bool writeOk = writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    writer.reset(); // flush & close file stream completely before moving

    if (! writeOk)
    {
        tmpFile.deleteFile();
        return false;
    }

    if (targetFile.existsAsFile())
        targetFile.deleteFile();

    if (! tmpFile.moveFileTo (targetFile))
    {
        tmpFile.deleteFile();
        return false;
    }

    return true;
}

void OfflineRenderer::run()
{
    while (! threadShouldExit())
    {
        if (! hasPendingJob.load (std::memory_order_acquire))
        {
            wait (100);
            continue;
        }

        // Debounce: wait until no newer job arrives for kDebounceMs.
        const auto observedGen = jobGeneration.load (std::memory_order_acquire);
        wait (kDebounceMs);
        if (threadShouldExit())
            break;

        if (jobGeneration.load (std::memory_order_acquire) != observedGen)
            continue;

        RenderJob job;
        {
            const juce::ScopedLock sl (jobLock);
            job.inputSlice.makeCopyOf (pendingJob.inputSlice);
            job.sampleRate = pendingJob.sampleRate;
            job.params = pendingJob.params;
            job.generation = pendingJob.generation;
        }

        cancelCurrentJob.store (false, std::memory_order_release);
        hasPendingJob.store (false, std::memory_order_release);

        auto rendered = FXProcessor::renderOffline (job.inputSlice,
                                                    job.sampleRate,
                                                    job.params,
                                                    kRenderTailSeconds,
                                                    &cancelCurrentJob);

        if (threadShouldExit())
            break;

        if (cancelCurrentJob.load (std::memory_order_acquire)
            || jobGeneration.load (std::memory_order_acquire) != job.generation)
        {
            hasPendingJob.store (true, std::memory_order_release);
            status.store (Status::Rendering, std::memory_order_release);
            continue;
        }

        if (rendered.getNumSamples() <= 0)
        {
            status.store (Status::Error, std::memory_order_release);
            continue;
        }

        const auto targetFile = getOrCreateTargetFile();
        const bool ok = writeWav32Float (targetFile, rendered, job.sampleRate);

        if (! ok)
        {
            status.store (Status::Error, std::memory_order_release);
            continue;
        }

        {
            const juce::ScopedLock sl (resultLock);
            readyFile = targetFile;
            renderedAudio = std::move (rendered);
            renderedSampleRate = job.sampleRate;
        }

        resultRevision.fetch_add (1, std::memory_order_acq_rel);
        status.store (Status::Ready, std::memory_order_release);
    }
}
