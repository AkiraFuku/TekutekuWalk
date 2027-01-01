#pragma once
#include <chrono>
#include <cstdint>
#include <d3d12.h>
#include <string>
#include <vector>
#include <wrl/client.h>
#include "Singleton.h"

namespace F9Engine {

class PerfRecorder : public Singleton<PerfRecorder> {
public:
    friend class Singleton<PerfRecorder>;
    friend struct std::default_delete<PerfRecorder>;

    struct RailBenchRow {
        int subdivisions = 0;
        size_t tableEntries = 0;
        size_t tableBytes = 0;
        double rebuildUs = 0.0;
        double totalLength = 0.0;
        double lengthErrorM = 0.0;
        double lookupAvgNs = 0.0;
    };

    struct CpuPbdBenchRow {
        int width = 0;
        int height = 0;
        int pointCount = 0;
        int constraintCount = 0;
        int iterations = 0;
        double stepAvgUs = 0.0;
    };

    void Initialize(ID3D12Device* device, ID3D12CommandQueue* commandQueue,
                    const std::string& gpuAdapterName, uint32_t width, uint32_t height);
    void Finalize();

    void SetCurrentStageName(const std::string& stageName);

    void BeginFrame();
    void EndFrame(double rawFrameDeltaSec);

    void RecordInputSample(double cpuUs, size_t cmdCount,
                           size_t variantBytes, size_t bufferBytes, size_t maxCmds);

    // PbdCloth::DispatchGpuSimulation() から呼ばれる GPU Timestamp フック
    void MarkPbdBegin(ID3D12GraphicsCommandList* commandList);
    void MarkPbdConstraintBegin(ID3D12GraphicsCommandList* commandList);
    void MarkPbdConstraintEnd(ID3D12GraphicsCommandList* commandList);
    void MarkPbdEnd(ID3D12GraphicsCommandList* commandList);
    void RecordPbdDispatchMeta(double cpuUs, int width, int height,
                               uint32_t constraintCount, uint32_t colorCount,
                               int iterations, int executedSteps, float dt);

    void RecordRailBenchmark(const std::string& stageName, const std::vector<RailBenchRow>& rows);
    void RecordCpuPbdBenchmark(const std::vector<CpuPbdBenchRow>& rows);

    bool HasRailBenchmark() const { return !railBenchRows_.empty(); }
    bool HasCpuPbdBenchmark() const { return !cpuPbdBenchRows_.empty(); }

    void DumpLogFile(const std::string& reason);

protected:
    PerfRecorder() = default;
    ~PerfRecorder() override = default;

private:
    void CollectGpuTimestamps();
    static std::string GetBuildConfigName();

    bool initialized_ = false;
    std::string gpuAdapterName_ = "Unknown GPU";
    uint32_t screenWidth_ = 1280;
    uint32_t screenHeight_ = 720;
    std::string currentStageName_ = "None";

    // GPU Timestamp Query (4スロット: PbdBegin, ConstraintBegin, ConstraintEnd, PbdEnd)
    Microsoft::WRL::ComPtr<ID3D12QueryHeap> timestampHeap_;
    Microsoft::WRL::ComPtr<ID3D12Resource> timestampReadback_;
    uint64_t gpuTimestampFreq_ = 0;
    bool pbdQueryRecordedThisFrame_ = false;

    // フレーム統計
    std::chrono::steady_clock::time_point frameStartTime_{};
    std::vector<double> cpuFrameMsSamples_;
    std::vector<double> rawDeltaMsSamples_;
    uint64_t stageFrameCounter_ = 0;
    bool autoDumpedForStage_ = false;
    bool prevF9Down_ = false;

    // Input / CommandBuffer 統計
    double inputCpuUsSum_ = 0.0;
    uint64_t inputSampleCount_ = 0;
    size_t maxCommandCountPeak_ = 0;
    size_t variantBytes_ = 0;
    size_t bufferBytes_ = 0;
    size_t maxCommandsCap_ = 16;

    // GPU PBD 統計（定常1ステップ実行フレーム）
    std::vector<double> pbdGpuTotalUsSamples_;
    std::vector<double> pbdGpuConstraintUsSamples_;
    std::vector<double> pbdCpuDispatchUsSamples_;
    int pbdWidth_ = 0;
    int pbdHeight_ = 0;
    uint32_t pbdConstraintCount_ = 0;
    uint32_t pbdColorCount_ = 0;
    int pbdIterations_ = 0;
    float pbdDt_ = 1.0f / 60.0f;

    // ベンチマーク結果
    std::string railBenchStageName_;
    std::vector<RailBenchRow> railBenchRows_;
    std::vector<CpuPbdBenchRow> cpuPbdBenchRows_;
};

} // namespace F9Engine
