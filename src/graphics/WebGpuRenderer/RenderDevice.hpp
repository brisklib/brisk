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
#pragma once

#include <sstream>

#include <brisk/core/Brisk.h>

#ifndef BRISK_EMSCRIPTEN
#include <dawn/native/DawnNative.h>
#include <dawn/webgpu_cpp_print.h>
#endif

#include <brisk/graphics/Renderer.hpp>
#include <brisk/graphics/WebGpu.hpp>

#include "../Atlas.hpp"

namespace Brisk {

template <typename T>
inline std::string str(const T& value) {
    std::stringstream ss;
    ss << value;
    return ss.str();
};

class WindowRenderTargetWebGpu;
class ImageRenderTargetWebGpu;
class RenderEncoderWebGpu;
class ImageBackendWebGpu;

namespace Internal {

template <typename T>
struct aligned_bytes {
    alignas(T) std::byte data[sizeof(T)];

    T* get() {
        return std::launder(reinterpret_cast<T*>(data));
    }
};
} // namespace Internal

class RenderDeviceWebGpu final : public RenderDevice,
                                 public std::enable_shared_from_this<RenderDeviceWebGpu> {
public:
    status<RenderDeviceError> init();

    RendererBackend backend() const noexcept {
        return RendererBackend::WebGpu;
    }

    bool dualSourceBlendingSupported() const noexcept final {
        return m_dualSourceBlendingSupported;
    }

    bool valid() const noexcept final {
        return !m_gpuState->lost.load(std::memory_order_acquire);
    }

    void onDeviceLost(DeviceLostCallback callback) final;

    RenderDeviceInfo info() const final;

    expected<Rc<WindowRenderTarget>, GpuError> createWindowTarget(
        const NativeWindow* window, PixelType type = PixelType::U8Gamma,
        DepthStencilType depthStencil = DepthStencilType::None, int samples = 1) final;

    expected<Rc<ImageRenderTarget>, GpuError> createImageTarget(
        Size frameSize, PixelType type = PixelType::U8Gamma,
        DepthStencilType depthStencil = DepthStencilType::None, int samples = 1) final;

    Rc<RenderEncoder> createEncoder() final;

    RenderResources& resources() final {
        return m_resources;
    }

    RenderLimits limits() const final;

    expected<void, GpuError> createImageBackend(Rc<Image> image) final;

    RenderDeviceWebGpu(RendererDeviceSelection deviceSelection, NativeDisplayHandle display);
    ~RenderDeviceWebGpu();

private:
    friend class WindowRenderTargetWebGpu;
    friend class ImageRenderTargetWebGpu;
    friend class RenderEncoderWebGpu;
    friend class ImageBackendWebGpu;
    friend bool webgpuFromContext(RenderContext&, wgpu::Device&, wgpu::TextureView&);

    RendererDeviceSelection m_deviceSelection;
    NativeDisplayHandle m_display;
#ifndef BRISK_EMSCRIPTEN
    std::unique_ptr<dawn::native::Instance> m_nativeInstance;
    dawn::native::Adapter m_nativeAdapter;
#endif
    wgpu::Instance m_instance;
    wgpu::Adapter m_adapter;
    wgpu::Device m_device;
    wgpu::ShaderModule m_shader;
    wgpu::PipelineLayout m_pipelineLayout;

    wgpu::Sampler m_gradientSampler;
    wgpu::Sampler m_sampler;
    wgpu::BindGroupLayout m_bindGroupLayout;
    wgpu::Texture m_dummyTexture;
    wgpu::TextureView m_dummyTextureView;
    using PipelineCacheKey = std::tuple<wgpu::TextureFormat, bool>;
    std::map<PipelineCacheKey, wgpu::RenderPipeline> m_pipelineCache;
    RenderResources m_resources;
    RenderLimits m_limits;
    bool m_timestampQuerySupported     = false;
    bool m_dualSourceBlendingSupported = true;
    bool m_float32FilterableSupported  = true;
#ifdef BRISK_EMSCRIPTEN
    bool m_unorm16Supported          = false;
    bool m_float32BlendableSupported = false;
#endif

    bool createDevice();
    void createSamplers();
    void wait();
    wgpu::RenderPipeline createPipeline(wgpu::TextureFormat renderFormat, bool dualSourceBlending);
    expected<void, GpuError> updateBackBuffer(BackBufferWebGpu& buffer, PixelType type,
                                              DepthStencilType depthType, int samples);
};

} // namespace Brisk
