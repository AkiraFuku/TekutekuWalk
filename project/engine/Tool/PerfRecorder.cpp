#include "PerfRecorder.h"
#include "Logger.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <sstream>

namespace F9Engine {

namespace {

double ComputeMean(const std::vector<double>& v) {
    if (v.empty()) return 0.0;
    double sum = std::accumulate(v.begin(), v.end(), 0.0);
    return sum / static_cast<double>(v.size());
}

double ComputePercentile(std::vector<double> v, double pct) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    size_t idx = static_cast<size_t>(std::clamp(pct, 0.0, 1.0) * static_cast<double>(v.size() - 1));
    return v[idx];
}

double ComputeMax(const std::vector<double>& v) {
    if (v.empty()) return 0.0;
    return *std::max_element(v.begin(), v.end());
}

} // namespace

std::string PerfRecorder::GetBuildConfigName() {
#if defined(_DEBUG)
    return "Debug";
#elif defined(USE_IMGUI)
    return "Development";
#else
    return "Release";
#endif
}

void PerfRecorder::Initialize(ID3D12Device* device, ID3D12CommandQueue* commandQueue,
                              const std::string& gpuAdapterName, uint32_t width, uint32_t height) {
    gpuAdapterName_ = gpuAdapterName.empty() ? "Unknown GPU" : gpuAdapterName;
    screenWidth_ = width;
    screenHeight_ = height;

    if (device && commandQueue) {
        if (SUCCEEDED(commandQueue->GetTimestampFrequency(&gpuTimestampFreq_)) && gpuTimestampFreq_ > 0) {
            D3D12_QUERY_HEAP_DESC heapDesc{};
            heapDesc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
            heapDesc.Count = 4;
            heapDesc.NodeMask = 0;

            if (SUCCEEDED(device->CreateQueryHeap(&heapDesc, IID_PPV_ARGS(&timestampHeap_)))) {
                D3D12_HEAP_PROPERTIES readbackProps{};
                readbackProps.Type = D3D12_HEAP_TYPE_READBACK;

                D3D12_RESOURCE_DESC bufDesc{};
                bufDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
                bufDesc.Width = sizeof(uint64_t) * 4;
                bufDesc.Height = 1;
                bufDesc.DepthOrArraySize = 1;
                bufDesc.MipLevels = 1;
                bufDesc.SampleDesc.Count = 1;
                bufDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

                device->CreateCommittedResource(
                    &readbackProps,
                    D3D12_HEAP_FLAG_NONE,
                    &bufDesc,
                    D3D12_RESOURCE_STATE_COPY_DEST,
                    nullptr,
                    IID_PPV_ARGS(&timestampReadback_));
            }
        }
    }

    cpuFrameMsSamples_.reserve(2048);
    rawDeltaMsSamples_.reserve(2048);
    pbdGpuTotalUsSamples_.reserve(2048);
    pbdGpuConstraintUsSamples_.reserve(2048);
    pbdCpuDispatchUsSamples_.reserve(2048);
    initialized_ = true;
}

void PerfRecorder::Finalize() {
    if (initialized_ && !cpuFrameMsSamples_.empty()) {
        DumpLogFile("OnExit");
    }
    timestampReadback_.Reset();
    timestampHeap_.Reset();
    initialized_ = false;
}

void PerfRecorder::SetCurrentStageName(const std::string& stageName) {
    currentStageName_ = stageName;
    stageFrameCounter_ = 0;
    autoDumpedForStage_ = false;
    cpuFrameMsSamples_.clear();
    rawDeltaMsSamples_.clear();
    pbdGpuTotalUsSamples_.clear();
    pbdGpuConstraintUsSamples_.clear();
    pbdCpuDispatchUsSamples_.clear();
    inputCpuUsSum_ = 0.0;
    inputSampleCount_ = 0;
    maxCommandCountPeak_ = 0;
}

void PerfRecorder::BeginFrame() {
    if (!initialized_) return;
    frameStartTime_ = std::chrono::steady_clock::now();
    pbdQueryRecordedThisFrame_ = false;
}

void PerfRecorder::EndFrame(double rawFrameDeltaSec) {
    if (!initialized_) return;

    auto now = std::chrono::steady_clock::now();
    double cpuMs = std::chrono::duration<double, std::milli>(now - frameStartTime_).count();
    double deltaMs = rawFrameDeltaSec * 1000.0;

    // 初期読み込みスパイクを避けるため、各ステージ最初の30フレームはウォームアップ除外
    ++stageFrameCounter_;
    if (stageFrameCounter_ > 30) {
        if (cpuFrameMsSamples_.size() < 3600) {
            cpuFrameMsSamples_.push_back(cpuMs);
        }
        if (deltaMs > 0.0 && deltaMs < 500.0 && rawDeltaMsSamples_.size() < 3600) {
            rawDeltaMsSamples_.push_back(deltaMs);
        }
        CollectGpuTimestamps();
    } else {
        pbdQueryRecordedThisFrame_ = false;
    }

    // 330フレーム（ウォームアップ30 + 実測300フレーム）到達時に自動ログ出力
    if (!autoDumpedForStage_ && stageFrameCounter_ >= 330 && currentStageName_ != "None") {
        autoDumpedForStage_ = true;
        DumpLogFile("Auto300Frames");
    }

    // F9 キー押下エッジでいつでも即時ログ出力（Release でも使用可能）
    bool f9Down = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
    if (f9Down && !prevF9Down_) {
        DumpLogFile("Manual_F9");
    }
    prevF9Down_ = f9Down;
}

void PerfRecorder::RecordInputSample(double cpuUs, size_t cmdCount,
                                     size_t variantBytes, size_t bufferBytes, size_t maxCmds) {
    if (!initialized_) return;
    inputCpuUsSum_ += cpuUs;
    ++inputSampleCount_;
    if (cmdCount > maxCommandCountPeak_) {
        maxCommandCountPeak_ = cmdCount;
    }
    variantBytes_ = variantBytes;
    bufferBytes_ = bufferBytes;
    maxCommandsCap_ = maxCmds;
}

void PerfRecorder::MarkPbdBegin(ID3D12GraphicsCommandList* commandList) {
    if (!initialized_ || !timestampHeap_ || !commandList) return;
    commandList->EndQuery(timestampHeap_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0);
}

void PerfRecorder::MarkPbdConstraintBegin(ID3D12GraphicsCommandList* commandList) {
    if (!initialized_ || !timestampHeap_ || !commandList) return;
    commandList->EndQuery(timestampHeap_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 1);
}

void PerfRecorder::MarkPbdConstraintEnd(ID3D12GraphicsCommandList* commandList) {
    if (!initialized_ || !timestampHeap_ || !commandList) return;
    commandList->EndQuery(timestampHeap_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2);
}

void PerfRecorder::MarkPbdEnd(ID3D12GraphicsCommandList* commandList) {
    if (!initialized_ || !timestampHeap_ || !timestampReadback_ || !commandList) return;
    commandList->EndQuery(timestampHeap_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 3);
    commandList->ResolveQueryData(
        timestampHeap_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0, 4,
        timestampReadback_.Get(), 0);
    pbdQueryRecordedThisFrame_ = true;
}

void PerfRecorder::RecordPbdDispatchMeta(double cpuUs, int width, int height,
                                         uint32_t constraintCount, uint32_t colorCount,
                                         int iterations, int executedSteps, float dt) {
    if (!initialized_) return;
    pbdWidth_ = width;
    pbdHeight_ = height;
    pbdConstraintCount_ = constraintCount;
    pbdColorCount_ = colorCount;
    pbdIterations_ = iterations;
    pbdDt_ = dt;
    if (executedSteps == 1 && stageFrameCounter_ > 30 && pbdCpuDispatchUsSamples_.size() < 3600) {
        pbdCpuDispatchUsSamples_.push_back(cpuUs);
    }
}

void PerfRecorder::CollectGpuTimestamps() {
    if (!pbdQueryRecordedThisFrame_ || !timestampReadback_ || gpuTimestampFreq_ == 0) {
        pbdQueryRecordedThisFrame_ = false;
        return;
    }
    pbdQueryRecordedThisFrame_ = false;

    uint64_t* timestamps = nullptr;
    D3D12_RANGE readRange{ 0, sizeof(uint64_t) * 4 };
    if (SUCCEEDED(timestampReadback_->Map(0, &readRange, reinterpret_cast<void**>(&timestamps))) && timestamps) {
        if (timestamps[3] >= timestamps[0] && timestamps[2] >= timestamps[1]) {
            const double scaleUs = 1000000.0 / static_cast<double>(gpuTimestampFreq_);
            const double totalUs = static_cast<double>(timestamps[3] - timestamps[0]) * scaleUs;
            const double constraintUs = static_cast<double>(timestamps[2] - timestamps[1]) * scaleUs;
            if (totalUs >= 0.0 && totalUs < 100000.0 && pbdGpuTotalUsSamples_.size() < 3600) {
                pbdGpuTotalUsSamples_.push_back(totalUs);
                pbdGpuConstraintUsSamples_.push_back(constraintUs);
            }
        }
        D3D12_RANGE emptyRange{ 0, 0 };
        timestampReadback_->Unmap(0, &emptyRange);
    }
}

void PerfRecorder::RecordRailBenchmark(const std::string& stageName, const std::vector<RailBenchRow>& rows) {
    railBenchStageName_ = stageName;
    railBenchRows_ = rows;
}

void PerfRecorder::RecordCpuPbdBenchmark(const std::vector<CpuPbdBenchRow>& rows) {
    cpuPbdBenchRows_ = rows;
}

void PerfRecorder::DumpLogFile(const std::string& reason) {
    std::error_code ec;
    std::filesystem::create_directories("logs", ec);

    const std::string cfgName = GetBuildConfigName();
    const std::string filePath = "logs/perf_benchmark_" + cfgName + ".txt";

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3);
    oss << "====================================================================\n";
    oss << " TekutekuWalk Performance Benchmark Log (" << reason << ")\n";
    oss << "====================================================================\n";
    oss << "[Environment]\n";
    oss << "  BuildConfig : " << cfgName << " (x64)\n";
    oss << "  GPU Adapter : " << gpuAdapterName_ << "\n";
    oss << "  Resolution  : " << screenWidth_ << " x " << screenHeight_ << "\n";
    oss << "  Stage       : " << currentStageName_ << "\n";
    oss << "  Samples     : " << cpuFrameMsSamples_.size() << " frames (after 30F warmup)\n\n";

    // 1. Frame timing & FPS
    const double avgDeltaMs = ComputeMean(rawDeltaMsSamples_);
    const double maxDeltaMs = ComputeMax(rawDeltaMsSamples_);
    const double avgFps = (avgDeltaMs > 0.001) ? (1000.0 / avgDeltaMs) : 0.0;
    const double minFps = (maxDeltaMs > 0.001) ? (1000.0 / maxDeltaMs) : 0.0;

    oss << "[1. Frame Performance]\n";
    oss << "  Avg FPS           : " << avgFps << " fps\n";
    oss << "  Min FPS           : " << minFps << " fps\n";
    oss << "  Frame Delta Avg   : " << avgDeltaMs << " ms (P99: "
        << ComputePercentile(rawDeltaMsSamples_, 0.99) << " ms, Max: " << maxDeltaMs << " ms)\n";
    oss << "  CPU Frame Avg     : " << ComputeMean(cpuFrameMsSamples_) << " ms (P99: "
        << ComputePercentile(cpuFrameMsSamples_, 0.99) << " ms, Max: " << ComputeMax(cpuFrameMsSamples_) << " ms)\n\n";

    // 2. CommandBuffer & InputHandler
    const double avgInputUs = (inputSampleCount_ > 0)
        ? (inputCpuUsSum_ / static_cast<double>(inputSampleCount_)) : 0.0;
    oss << "[2. CommandBuffer & InputHandler (P12 / P15)]\n";
    oss << "  kMaxCommands      : " << maxCommandsCap_ << "\n";
    oss << "  sizeof(Variant)   : " << variantBytes_ << " bytes\n";
    oss << "  sizeof(Buffer)    : " << bufferBytes_ << " bytes (Stack/Member fixed, Heap alloc/frame = 0)\n";
    oss << "  Peak Cmds / Frame : " << maxCommandCountPeak_ << " / " << maxCommandsCap_ << "\n";
    oss << "  HandleInput Avg   : " << avgInputUs << " us (" << inputSampleCount_ << " samples)\n\n";

    // 3. GPU PBD Cloth
    oss << "[3. GPU PBD Cloth Simulation (P17 / P18 / P19 / P20)]\n";
    if (!pbdGpuTotalUsSamples_.empty()) {
        const double gpuTotalAvgUs = ComputeMean(pbdGpuTotalUsSamples_);
        const double gpuTotalP99Us = ComputePercentile(pbdGpuTotalUsSamples_, 0.99);
        const double gpuConstAvgUs = ComputeMean(pbdGpuConstraintUsSamples_);
        const double cpuDispAvgUs = ComputeMean(pbdCpuDispatchUsSamples_);
        const uint32_t constraintDispatches = pbdColorCount_ * static_cast<uint32_t>(pbdIterations_);
        oss << "  Grid / Constraints : " << pbdWidth_ << "x" << pbdHeight_
            << " (" << (pbdWidth_ * pbdHeight_) << " pts) / " << pbdConstraintCount_ << " constraints\n";
        oss << "  Colors x Iters     : " << pbdColorCount_ << " colors x " << pbdIterations_
            << " iters = " << constraintDispatches << " constraint dispatches/step\n";
        oss << "  Fixed dt           : " << pbdDt_ << " s (60 Hz), Unit = meter\n";
        oss << "  GPU Total (5-pass) : " << gpuTotalAvgUs << " us (" << (gpuTotalAvgUs / 1000.0)
            << " ms)  [P99: " << gpuTotalP99Us << " us, Samples: " << pbdGpuTotalUsSamples_.size() << "]\n";
        oss << "  GPU Constr+Coll    : " << gpuConstAvgUs << " us (" << (gpuConstAvgUs / 1000.0)
            << " ms)  [Share: " << ((gpuTotalAvgUs > 0.001) ? (gpuConstAvgUs / gpuTotalAvgUs * 100.0) : 0.0) << "%]\n";
        oss << "  CPU Record Time    : " << cpuDispAvgUs << " us\n\n";
    } else {
        oss << "  (No Boss PBD Cloth active in this stage. Load Boss stage and press F9 or wait 300F.)\n\n";
    }

    // 4. CPU PBD Scalability Comparison
    oss << "[4. CPU PbdSolver Scalability Reference (1 step = 5 iters, CPU single-thread)]\n";
    if (!cpuPbdBenchRows_.empty()) {
        oss << "  Grid      Points  Constraints  CPU Step Avg (us)   CPU Step Avg (ms)\n";
        for (const auto& r : cpuPbdBenchRows_) {
            oss << "  " << std::setw(2) << r.width << "x" << std::setw(2) << r.height
                << "     " << std::setw(5) << r.pointCount
                << "   " << std::setw(10) << r.constraintCount
                << "   " << std::setw(15) << r.stepAvgUs
                << "   " << std::setw(15) << (r.stepAvgUs / 1000.0) << "\n";
        }
        oss << "\n";
    } else {
        oss << "  (Not recorded yet)\n\n";
    }

    // 5. RailPath Subdivision Benchmark
    oss << "[5. RailPath DistanceTable Subdivision Benchmark (P6 / P7)]\n";
    if (!railBenchRows_.empty()) {
        oss << "  Stage: " << railBenchStageName_ << " (Reference = 200 subdivisions/segment)\n";
        oss << "  Div/Seg  Entries   Bytes   Rebuild(us)   TotalLen(m)   ErrVs200(m)   LookupAvg(ns)\n";
        for (const auto& r : railBenchRows_) {
            oss << "  " << std::setw(6) << r.subdivisions
                << "   " << std::setw(6) << r.tableEntries
                << "  " << std::setw(6) << r.tableBytes
                << "   " << std::setw(10) << r.rebuildUs
                << "   " << std::setw(11) << r.totalLength
                << "   " << std::setw(11) << std::setprecision(5) << r.lengthErrorM
                << std::setprecision(3)
                << "   " << std::setw(12) << r.lookupAvgNs << "\n";
        }
        oss << "\n";
    } else {
        oss << "  (Not recorded yet)\n\n";
    }

    std::ofstream ofs(filePath, std::ios::out | std::ios::trunc);
    if (ofs.is_open()) {
        ofs << oss.str();
        ofs.close();
        Logger::Log("[PerfRecorder] Saved benchmark log -> " + filePath + " (" + reason + ")\n");
    }
}

} // namespace F9Engine
