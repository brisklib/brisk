/*
 * Brisk
 *
 * Cross-platform application framework
 * --------------------------------------------------------------
 *
 * Copyright (C) 2025 Brisk Developers
 *
 * This file is part of the Brisk library.
 *
 * Brisk is dual-licensed under the GNU General Public License, version 2 (GPL-2.0+),
 * and a commercial license. You may use, modify, and distribute this software under
 * the terms of the GPL-2.0+ license if you comply with its conditions.
 *
 * You should have received a copy of the GNU General Public License along with this program.
 * If not, see <http://www.gnu.org/licenses/>.
 *
 * If you do not wish to be bound by the GPL-2.0+ license, you must purchase a commercial
 * license. For commercial licensing options, please visit: https://brisklib.com
 */
#define BRISK_ALLOW_OS_HEADERS
#include "RenderDevice.hpp"

#include <brisk/core/App.hpp>
#include <brisk/core/Cryptography.hpp>
#include <brisk/core/Log.hpp>
#include <brisk/core/Resources.hpp>

#include "ImageBackend.hpp"
#include "ImageRenderTarget.hpp"
#include "RenderEncoder.hpp"
#include "WindowRenderTarget.hpp"

#ifdef BRISK_EMSCRIPTEN
#include <emscripten.h>
#endif

#ifdef BRISK_WINDOWS
#include <dawn/native/D3DBackend.h>

#include "../AdapterForMonitor.hpp"
#endif

namespace Brisk {

#ifndef BRISK_EMSCRIPTEN
static fs::path gpuCacheFolder() {
    fs::path folder = defaultFolder(DefaultFolder::AppUserData) / "gpu_cache";
    std::error_code ec;
    fs::create_directories(folder, ec);
    return folder;
}

static size_t loadCached(std::span<const std::byte> keyBytes, std::span<std::byte> valueBytes) {
    auto hash   = sha256(keyBytes);
    auto cached = readBytes(gpuCacheFolder() / toHex(hash));
    if (!cached) {
        return 0;
    }
    if (cached->size() <= valueBytes.size() && !valueBytes.empty()) {
        memcpy(valueBytes.data(), cached->data(), cached->size());
    }
    return cached->size();
}

static void storeCached(std::span<const std::byte> keyBytes, std::span<const std::byte> valueBytes) {
    auto hash   = sha256(keyBytes);
    std::ignore = writeBytes(gpuCacheFolder() / toHex(hash), valueBytes);
}
#endif

bool RenderDeviceWebGpu::createDevice() {
    ensureOnRenderThread();

#ifdef BRISK_EMSCRIPTEN
    m_instance = wgpu::CreateInstance();
    if (!m_instance)
        return false;

    wgpu::RequestAdapterOptions options{};
    options.powerPreference = staticMap(
        m_deviceSelection, RendererDeviceSelection::HighPerformance, wgpu::PowerPreference::HighPerformance,
        RendererDeviceSelection::LowPower, wgpu::PowerPreference::LowPower, wgpu::PowerPreference::Undefined);
    bool adapterDone = false;
    m_instance.RequestAdapter(&options, wgpu::CallbackMode::AllowSpontaneous,
                              [&adapterDone, this](wgpu::RequestAdapterStatus status, wgpu::Adapter adapter,
                                                   wgpu::StringView message) {
                                  if (status == wgpu::RequestAdapterStatus::Success)
                                      m_adapter = std::move(adapter);
                                  else
                                      BRISK_LOG_ERROR("WebGPU adapter request failed: {}",
                                                      std::string_view(message));
                                  adapterDone = true;
                              });
    while (!adapterDone)
        emscripten_sleep(0);
    if (!m_adapter)
        return false;

    m_dualSourceBlendingSupported = m_adapter.HasFeature(wgpu::FeatureName::DualSourceBlending);
    m_float32FilterableSupported  = m_adapter.HasFeature(wgpu::FeatureName::Float32Filterable);
    std::vector<wgpu::FeatureName> features;
    if (m_dualSourceBlendingSupported)
        features.push_back(wgpu::FeatureName::DualSourceBlending);
    if (m_float32FilterableSupported)
        features.push_back(wgpu::FeatureName::Float32Filterable);
    m_float32BlendableSupported = m_adapter.HasFeature(wgpu::FeatureName::Float32Blendable);
    if (m_float32BlendableSupported)
        features.push_back(wgpu::FeatureName::Float32Blendable);
    m_unorm16Supported = m_adapter.HasFeature(wgpu::FeatureName::TextureFormatsTier1);
    if (m_unorm16Supported)
        features.push_back(wgpu::FeatureName::TextureFormatsTier1);
    else if (m_adapter.HasFeature(wgpu::FeatureName::Unorm16TextureFormats)) {
        m_unorm16Supported = true;
        features.push_back(wgpu::FeatureName::Unorm16TextureFormats);
    }
    wgpu::DeviceDescriptor desc{};
    desc.requiredFeatureCount = features.size();
    desc.requiredFeatures     = features.data();
    desc.SetDeviceLostCallback(
        wgpu::CallbackMode::AllowSpontaneous,
        [state = m_gpuState](const wgpu::Device&, wgpu::DeviceLostReason, wgpu::StringView) {
            if (state->lost.exchange(true, std::memory_order_acq_rel))
                return;
            state->generation.fetch_add(1, std::memory_order_acq_rel);
            std::vector<DeviceLostCallback> callbacks;
            {
                std::lock_guard lock(state->mutex);
                callbacks = state->callbacks;
            }
            for (auto& callback : callbacks)
                if (callback)
                    callback();
        });
    desc.SetUncapturedErrorCallback([](const wgpu::Device&, wgpu::ErrorType type, wgpu::StringView message) {
        BRISK_LOG_ERROR("WGPU Error: {} {}", static_cast<uint32_t>(type), std::string_view(message));
    });
    bool deviceDone = false;
    m_adapter.RequestDevice(
        &desc, wgpu::CallbackMode::AllowSpontaneous,
        [&deviceDone, this](wgpu::RequestDeviceStatus status, wgpu::Device device, wgpu::StringView message) {
            if (status == wgpu::RequestDeviceStatus::Success)
                m_device = std::move(device);
            else
                BRISK_LOG_ERROR("WebGPU device request failed: {}", std::string_view(message));
            deviceDone = true;
        });
    while (!deviceDone)
        emscripten_sleep(0);
    return static_cast<bool>(m_device);
#else
    const char* instanceToggles[] = {
        "allow_unsafe_apis",
    };
    wgpu::DawnTogglesDescriptor instanceToggleDesc;
    instanceToggleDesc.enabledToggles     = instanceToggles;
    instanceToggleDesc.enabledToggleCount = std::size(instanceToggles);
    wgpu::InstanceDescriptor instanceDesc{};
    wgpu::InstanceFeatureName instanceFeatures[] = { wgpu::InstanceFeatureName::TimedWaitAny };
    wgpu::InstanceLimits instanceLimits{};
    instanceLimits.timedWaitAnyMaxCount = 1;
    instanceDesc.requiredFeatureCount   = std::size(instanceFeatures);
    instanceDesc.requiredFeatures       = instanceFeatures;
    instanceDesc.requiredLimits         = &instanceLimits;
    instanceDesc.nextInChain            = &instanceToggleDesc;

    m_nativeInstance =
        std::make_unique<dawn::native::Instance>(reinterpret_cast<WGPUInstanceDescriptor*>(&instanceDesc));

    wgpu::RequestAdapterOptions opt;

#ifdef BRISK_WINDOWS
    opt.backendType = wgpu::BackendType::D3D12;
    bool warp       = std::getenv("BRISK_USE_SOFTWARE_RENDERER") != nullptr;

    dawn::native::d3d::RequestAdapterOptionsLUID optLUID;
    if (m_display || warp) {
        ComPtr<IDXGIFactory4> factory;
        HRESULT hr = CreateDXGIFactory2(0, IID_PPV_ARGS(factory.ReleaseAndGetAddressOf()));
        if (SUCCEEDED(hr)) {
            ComPtr<IDXGIAdapter> adapter;
            if (warp) {
                factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter));
            } else {
                adapter = adapterForMonitor(m_display.hMonitor(), factory);
            }
            if (adapter) {
                DXGI_ADAPTER_DESC adapterDesc;
                adapter->GetDesc(&adapterDesc);
                optLUID.adapterLUID = adapterDesc.AdapterLuid;
                opt.nextInChain     = &optLUID;
            }
        }
    }

#elif defined BRISK_APPLE
    opt.backendType = wgpu::BackendType::Metal;
#else
    opt.backendType = wgpu::BackendType::Vulkan;
#endif
    opt.powerPreference = staticMap(m_deviceSelection, RendererDeviceSelection::HighPerformance,
                                    wgpu::PowerPreference::HighPerformance, RendererDeviceSelection::LowPower,
                                    wgpu::PowerPreference::LowPower, wgpu::PowerPreference::Undefined);

    std::vector<dawn::native::Adapter> adapters = m_nativeInstance->EnumerateAdapters(&opt);
    if (adapters.empty() &&
        (opt.powerPreference != wgpu::PowerPreference::Undefined || opt.nextInChain != nullptr)) {
        opt.powerPreference = wgpu::PowerPreference::Undefined;
        opt.nextInChain     = nullptr;
        adapters            = m_nativeInstance->EnumerateAdapters(&opt);
    }

#ifdef BRISK_DEBUG_GPU
    for (size_t i = 0; i < adapters.size(); ++i) {
        wgpu::AdapterInfo info;
        wgpu::Adapter(adapters[i].Get()).GetInfo(&info);
        BRISK_LOG_INFO("GPU adapter [{}] {} {} {} {:08X}:{:08X}", i, std::string_view(info.vendor),
                       std::string_view(info.device), std::string_view(info.description), info.vendorID,
                       info.deviceID);
    }
    if (adapters.empty()) {
        BRISK_LOG_WARN("No GPU adapters found");
    }
#endif

    if (adapters.empty())
        return false;
    m_nativeAdapter = std::move(adapters.front());

    adapters.clear();
    m_adapter = wgpu::Adapter::Acquire(m_nativeAdapter.Get());

    wgpu::DeviceDescriptor deviceDesc{};
    static const wgpu::FeatureName feat[] = {
        wgpu::FeatureName::DualSourceBlending, wgpu::FeatureName::DawnNative,
        wgpu::FeatureName::Float32Filterable,  wgpu::FeatureName::Float32Blendable,
        wgpu::FeatureName::TimestampQuery, // < Must be last (optional)
    };
    deviceDesc.requiredFeatureCount = std::size(feat);
    deviceDesc.requiredFeatures     = feat;
    m_timestampQuerySupported       = m_adapter.HasFeature(wgpu::FeatureName::TimestampQuery);
    if (!m_timestampQuerySupported) {
        --deviceDesc.requiredFeatureCount;
    }

    wgpu::DawnCacheDeviceDescriptor deviceCache{};
    deviceCache.SetDawnLoadCacheDataCallback(&loadCached);
    deviceCache.SetDawnStoreCacheDataCallback(&storeCached);
    deviceDesc.nextInChain = &deviceCache;

    wgpu::DawnTogglesDescriptor deviceToggleDesc;
#ifdef BRISK_DEBUG_GPU
    const char* deviceTogglesEnable[] = {
        "dump_shaders",
        "disable_symbol_renaming",
    };
    deviceToggleDesc.enabledToggles     = deviceTogglesEnable;
    deviceToggleDesc.enabledToggleCount = std::size(deviceTogglesEnable);
#endif
    const char* deviceTogglesDisable[]   = { "timestamp_quantization" };
    deviceToggleDesc.disabledToggles     = deviceTogglesDisable;
    deviceToggleDesc.disabledToggleCount = std::size(deviceTogglesDisable);

    deviceCache.nextInChain              = &deviceToggleDesc;
    deviceDesc.SetDeviceLostCallback(
        wgpu::CallbackMode::AllowProcessEvents,
        [state = m_gpuState](const wgpu::Device&, wgpu::DeviceLostReason, wgpu::StringView) {
            if (state->lost.exchange(true, std::memory_order_acq_rel))
                return;
            state->generation.fetch_add(1, std::memory_order_acq_rel);
            std::vector<DeviceLostCallback> callbacks;
            {
                std::lock_guard lock(state->mutex);
                callbacks = state->callbacks;
            }
            for (auto& callback : callbacks) {
                if (callback)
                    callback();
            }
        });
    deviceDesc.SetUncapturedErrorCallback(
        [](const wgpu::Device&, wgpu::ErrorType type, wgpu::StringView message) {
            BRISK_LOG_ERROR("WGPU Error: {} {}", str(type), std::string_view(message));
            if (type != wgpu::ErrorType::OutOfMemory) {
                bool validationOrInternal =
                    type == wgpu::ErrorType::Validation || type == wgpu::ErrorType::Internal;
                BRISK_ASSERT_FALSE(validationOrInternal);
            }
        });
    m_device = m_adapter.CreateDevice(&deviceDesc);
    if (!m_device)
        return false;

    BRISK_ASSERT(m_device.HasFeature(wgpu::FeatureName::DawnNative));
    m_device.SetLoggingCallback([](wgpu::LoggingType type, wgpu::StringView message) {
        BRISK_LOG_INFO("WGPU Info: {} {}", str(type), std::string_view(message));
    });

    m_instance = wgpu::Instance::Acquire(m_nativeInstance->Get());
    m_instance.ProcessEvents();

#if 0
    std::vector<wgpu::FeatureName> features;
    size_t featureCount = m_device.EnumerateFeatures(nullptr);
    features.resize(featureCount);
    m_device.EnumerateFeatures(features.data());
    for (wgpu::FeatureName f : features) {
        BRISK_LOG_INFO("WebGPU feature {}", str(f));
    }
#endif

    return true;
#endif // BRISK_EMSCRIPTEN
}

RenderDeviceWebGpu::RenderDeviceWebGpu(RendererDeviceSelection deviceSelection, NativeDisplayHandle display)
    : m_deviceSelection(deviceSelection), m_display(display) {
    ensureOnRenderThread();
}

void RenderDeviceWebGpu::onDeviceLost(DeviceLostCallback callback) {
    std::lock_guard lock(m_gpuState->mutex);
    if (!valid()) {
        callback();
        return;
    }
    m_gpuState->callbacks.push_back(std::move(callback));
}

status<RenderDeviceError> RenderDeviceWebGpu::init() {
    ensureOnRenderThread();
    if (!createDevice()) {
        return unexpected(RenderDeviceError::Unsupported);
    }

    auto wgslShader = Resources::loadText("webgpu/webgpu.wgsl");
#ifdef BRISK_EMSCRIPTEN
    if (!m_dualSourceBlendingSupported) {
        auto replace = [&wgslShader](std::string_view from, std::string_view to) {
            const auto pos = wgslShader.find(from);
            BRISK_ASSERT(pos != std::string::npos);
            if (pos != std::string::npos)
                wgslShader.replace(pos, from.size(), to);
        };
        replace("enable dual_source_blending;", "");
        replace("@location(0) @blend_src(0) color:", "color:");
        replace("@location(0) @blend_src(1) blend:", "blend:");
        replace("@fragment /**/fn fragmentMain(in: VertexOutput) -> FragOut",
                "fn fragmentMainFallback(in: VertexOutput) -> FragOut");
        wgslShader += "\n@fragment fn fragmentMain(in: VertexOutput) -> @location(0) vec4<f32> { return "
                      "fragmentMainFallback(in).color; }\n";
    }
#endif

    wgpu::ShaderSourceWGSL wgslDesc{};
    wgslDesc.code = std::string_view(wgslShader);

    wgpu::ShaderModuleDescriptor shaderModuleDescriptor{ .nextInChain = &wgslDesc };
    m_shader                                          = m_device.CreateShaderModule(&shaderModuleDescriptor);

    std::array<wgpu::BindGroupLayoutEntry, 9> entries = {
        wgpu::BindGroupLayoutEntry{
            // constant
            .binding    = 1,
            .visibility = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
            .buffer =
                wgpu::BufferBindingLayout{
                    .type             = wgpu::BufferBindingType::Uniform,
                    .hasDynamicOffset = true,
                    .minBindingSize   = sizeof(RenderState),
                },
        },
        wgpu::BindGroupLayoutEntry{
            // constantPerFrame
            .binding    = 2,
            .visibility = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
            .buffer =
                wgpu::BufferBindingLayout{
                    .type           = wgpu::BufferBindingType::Uniform,
                    .minBindingSize = sizeof(ConstantPerFrame),
                },
        },
        wgpu::BindGroupLayoutEntry{
            // data
            .binding    = 3,
            .visibility = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment,
            .buffer =
                wgpu::BufferBindingLayout{
                    .type           = wgpu::BufferBindingType::ReadOnlyStorage,
                    .minBindingSize = sizeof(Simd<uint32_t, 4>),
                },
        },
        wgpu::BindGroupLayoutEntry{
            // fontTex_t
            .binding    = 9,
            .visibility = wgpu::ShaderStage::Fragment,
            .texture =
                wgpu::TextureBindingLayout{
                    .sampleType = wgpu::TextureSampleType::Float,
                },
        },
        wgpu::BindGroupLayoutEntry{
            // grad_s
            .binding    = 7,
            .visibility = wgpu::ShaderStage::Fragment,
            .sampler =
                wgpu::SamplerBindingLayout{
                    .type = wgpu::SamplerBindingType::Filtering,
                },
        },
        wgpu::BindGroupLayoutEntry{
            // grad_t
            .binding    = 8,
            .visibility = wgpu::ShaderStage::Fragment,
            .texture =
                wgpu::TextureBindingLayout{
                    .sampleType = m_float32FilterableSupported ? wgpu::TextureSampleType::Float
                                                               : wgpu::TextureSampleType::UnfilterableFloat,
                },
        },
        wgpu::BindGroupLayoutEntry{
            // sourceTexture_s
            .binding    = 6,
            .visibility = wgpu::ShaderStage::Fragment,
            .sampler =
                wgpu::SamplerBindingLayout{
                    .type = wgpu::SamplerBindingType::Filtering,
                },
        },
        wgpu::BindGroupLayoutEntry{
            // sourceTexture_t
            .binding    = 10,
            .visibility = wgpu::ShaderStage::Fragment,
            .texture =
                wgpu::TextureBindingLayout{
                    .sampleType = wgpu::TextureSampleType::Float,
                },
        },
        wgpu::BindGroupLayoutEntry{
            // backTexture_t
            .binding    = 11,
            .visibility = wgpu::ShaderStage::Fragment,
            .texture =
                wgpu::TextureBindingLayout{
                    .sampleType = wgpu::TextureSampleType::Float,
                },
        },
    };

    // Create a bind group layout
    wgpu::BindGroupLayoutDescriptor bindGroupLayoutDesc;
    bindGroupLayoutDesc.entryCount = entries.size();
    bindGroupLayoutDesc.entries    = entries.data();
    m_bindGroupLayout              = m_device.CreateBindGroupLayout(&bindGroupLayoutDesc);

    wgpu::PipelineLayoutDescriptor pipelineLayoutDesc{
        .bindGroupLayoutCount = 1,
        .bindGroupLayouts     = &m_bindGroupLayout,
    };
    m_pipelineLayout = m_device.CreatePipelineLayout(&pipelineLayoutDesc);

    createSamplers();

    wgpu::Limits limits;
#ifdef BRISK_EMSCRIPTEN
    if (m_device.GetLimits(&limits) != wgpu::Status::Success) {
#else
    if (!m_device.GetLimits(&limits)) {
#endif
        return unexpected(RenderDeviceError::Unsupported);
    }

#ifdef BRISK_EMSCRIPTEN
    if (limits.maxTextureDimension2D < Internal::max2DTextureSize)
        return unexpected(RenderDeviceError::Unsupported);
#endif
    m_limits.maxGradients = 1024;
    m_limits.maxAtlasSize =
        std::min(limits.maxTextureDimension2D * limits.maxTextureDimension2D, 128u * 1048576u);
    m_limits.maxDataSize = limits.maxStorageBufferBindingSize / sizeof(uint32_t);

    m_resources.spriteAtlas.reset(
        new SpriteAtlas(256 * 1024, m_limits.maxAtlasSize, 256 * 1024, &m_resources.mutex));

    m_resources.gradientAtlas.reset(new GradientAtlas(m_limits.maxGradients, &m_resources.mutex));

    return {};
}

wgpu::RenderPipeline RenderDeviceWebGpu::createPipeline(wgpu::TextureFormat renderFormat,
                                                        bool dualSourceBlending) {
    ensureOnRenderThread();
    if (auto it = m_pipelineCache.find(std::make_tuple(renderFormat, dualSourceBlending));
        it != m_pipelineCache.end()) {
        return it->second;
    }
    wgpu::BlendState blendState{
        .color =
            {
                .operation = wgpu::BlendOperation::Add,
                .srcFactor = wgpu::BlendFactor::One,
            },
        .alpha =
            {
                .operation = wgpu::BlendOperation::Add,
                .srcFactor = wgpu::BlendFactor::One,
            },
    };
    if (dualSourceBlending) {
        blendState.color.dstFactor = wgpu::BlendFactor::OneMinusSrc1;
        blendState.alpha.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
    } else {
        blendState.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
        blendState.alpha.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
    }

    wgpu::ColorTargetState colorTargetState{
        .format = renderFormat,
        .blend  = &blendState,
    };

    wgpu::FragmentState fragmentState{
        .module      = m_shader,
        .targetCount = 1,
        .targets     = &colorTargetState,
    };

    wgpu::RenderPipelineDescriptor descriptor{};
    descriptor.layout             = m_pipelineLayout;
    descriptor.vertex.module      = m_shader;
    descriptor.primitive.topology = wgpu::PrimitiveTopology::TriangleStrip;
    descriptor.fragment           = &fragmentState;
    wgpu::RenderPipeline pipeline = m_device.CreateRenderPipeline(&descriptor);
    m_pipelineCache.insert_or_assign(std::make_tuple(renderFormat, dualSourceBlending), pipeline);
    return pipeline;
}

void RenderDeviceWebGpu::createSamplers() {
    ensureOnRenderThread();
    {
        wgpu::TextureDescriptor desc{
            .label  = "DummyTexture",
            .usage  = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst,
            .size   = wgpu::Extent3D{ 1, 1 },
            .format = wgpu::TextureFormat::RGBA8Unorm,
        };
        m_dummyTexture     = m_device.CreateTexture(&desc);
        m_dummyTextureView = m_dummyTexture.CreateView();
    }
    {
        wgpu::SamplerDescriptor samplerDesc{
            .label     = "GradientSampler",
            .magFilter = wgpu::FilterMode::Linear,
        };
        m_gradientSampler = m_device.CreateSampler(&samplerDesc);
    }
    {
        wgpu::SamplerDescriptor samplerDesc{
            .label        = "sourceTextureSampler",
            .addressModeU = wgpu::AddressMode::Repeat,
            .addressModeV = wgpu::AddressMode::Repeat,
            .addressModeW = wgpu::AddressMode::Repeat,
            .magFilter    = wgpu::FilterMode::Linear,
            .minFilter    = wgpu::FilterMode::Linear,
        };
        m_sampler = m_device.CreateSampler(&samplerDesc);
    }
}

static const std::string_view wgpuBackends[] = {
    "Undefined", "Null", "WebGPU", "D3D11", "D3D12", "Metal", "Vulkan", "OpenGL", "OpenGLES",
};

RenderDeviceInfo RenderDeviceWebGpu::info() const {
    ensureOnRenderThread();
    wgpu::AdapterInfo props;
    m_adapter.GetInfo(&props);
    RenderDeviceInfo info;
    info.api        = "WebGPU/" + std::string(wgpuBackends[uint32_t(props.backendType)]);
    info.apiVersion = 0;
    info.vendor     = props.vendor;
    info.device = fmt::format("{}/{}", std::string_view(props.device), std::string_view(props.description));
    return info;
}

expected<Rc<WindowRenderTarget>, GpuError> RenderDeviceWebGpu::createWindowTarget(
    const NativeWindow* window, PixelType type, DepthStencilType depthStencil, int samples) {
    ensureOnRenderThread();
    BRISK_ASSERT(window);
#ifdef BRISK_EMSCRIPTEN
    if ((type != PixelType::U8 && type != PixelType::U8Gamma) || depthStencil != DepthStencilType::None ||
        samples != 1)
        return unexpected(GpuError::UnsupportedFormat);
#endif
    auto target = rcnew WindowRenderTargetWebGpu(shared_from_this(), window, type, depthStencil, samples);
    if (!target->valid())
        return unexpected(valid() ? GpuError::UnsupportedFormat : GpuError::DeviceLost);
    return target;
}

expected<Rc<ImageRenderTarget>, GpuError> RenderDeviceWebGpu::createImageTarget(Size frameSize,
                                                                                PixelType type,
                                                                                DepthStencilType depthStencil,
                                                                                int samples) {
    ensureOnRenderThread();
    if (frameSize.width <= 0 || frameSize.height <= 0 || frameSize.longestSide() >= 16384)
        return unexpected(GpuError::SizeExceedsLimit);
#ifdef BRISK_EMSCRIPTEN
    if ((type == PixelType::U16 && !m_unorm16Supported) ||
        (type == PixelType::F32 && (!m_float32FilterableSupported || !m_float32BlendableSupported)) ||
        depthStencil != DepthStencilType::None || samples != 1)
        return unexpected(GpuError::UnsupportedFormat);
#endif
    auto target = rcnew ImageRenderTargetWebGpu(shared_from_this(), frameSize, type, depthStencil, samples);
    if (!target->valid())
        return unexpected(valid() ? GpuError::UnsupportedFormat : GpuError::DeviceLost);
    return target;
}

Rc<RenderEncoder> RenderDeviceWebGpu::createEncoder() {
    ensureOnRenderThread();
    return rcnew RenderEncoderWebGpu(shared_from_this());
}

RenderDeviceWebGpu::~RenderDeviceWebGpu() {
    ensureOnRenderThread();
    m_resources.reset();
    m_pipelineCache    = {};
    m_device           = nullptr;
    m_shader           = nullptr;
    m_pipelineLayout   = nullptr;
    m_gradientSampler  = nullptr;
    m_sampler          = nullptr;
    m_bindGroupLayout  = nullptr;
    m_dummyTexture     = nullptr;
    m_dummyTextureView = nullptr;

#ifndef BRISK_EMSCRIPTEN
    if (m_instance)
        m_instance.ProcessEvents();

    std::ignore     = m_adapter.MoveToCHandle(); // Avoid reference decrement
    m_nativeAdapter = nullptr;

    std::ignore     = m_instance.MoveToCHandle(); // Avoid reference decrement
    m_nativeInstance.reset();
#endif
}

expected<void, GpuError> RenderDeviceWebGpu::updateBackBuffer(BackBufferWebGpu& buffer, PixelType type,
                                                              DepthStencilType depthType, int samples) {
    ensureOnRenderThread();
    buffer.colorView = buffer.color.CreateView();
    if (!buffer.colorView)
        return unexpected(valid() ? GpuError::OutOfMemory : GpuError::DeviceLost);
    return {};
}

void RenderDeviceWebGpu::wait() {
    ensureOnRenderThread();
#ifdef BRISK_EMSCRIPTEN
    bool done = false;
    m_device.GetQueue().OnSubmittedWorkDone(wgpu::CallbackMode::AllowSpontaneous,
                                            [&done](wgpu::QueueWorkDoneStatus, wgpu::StringView) {
                                                done = true;
                                            });
    while (!done)
        emscripten_sleep(0);
#else
    wgpu::FutureWaitInfo future;
    future.future = m_device.GetQueue().OnSubmittedWorkDone(
        wgpu::CallbackMode::AllowProcessEvents,
        [](wgpu::QueueWorkDoneStatus status, wgpu::StringView message) {});
    m_instance.ProcessEvents();
    m_instance.WaitAny(1, &future, 1'000'000'000); // 1 second
    m_instance.ProcessEvents();
#endif
}

expected<void, GpuError> RenderDeviceWebGpu::createImageBackend(Rc<Image> image) {
    ensureOnRenderThread();
    BRISK_ASSERT(image);
    if (!image)
        return unexpected(GpuError::UnsupportedFormat);
    if (wgFormat(image->pixelType(), image->pixelFormat()) == wgpu::TextureFormat::Undefined) {
        return unexpected(GpuError::UnsupportedFormat);
    }
#ifdef BRISK_EMSCRIPTEN
    if ((image->pixelType() == PixelType::U16 && !m_unorm16Supported) ||
        (image->pixelType() == PixelType::F32 && !m_float32FilterableSupported))
        return unexpected(GpuError::UnsupportedFormat);
#endif
    auto result = getOrCreateBackend(shared_from_this(), std::move(image), true, false);
    if (!result)
        return unexpected(result.error());
    return {};
}

RenderLimits RenderDeviceWebGpu::limits() const {
    return m_limits;
}
} // namespace Brisk
