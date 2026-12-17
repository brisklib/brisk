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
#include "ImageBackend.hpp"

#include <brisk/core/Log.hpp>
#include <brisk/core/Utilities.hpp>

#ifdef BRISK_EMSCRIPTEN
#include <emscripten.h>
#endif

namespace Brisk {

expected<ImageBackendWebGpu*, GpuError> getOrCreateBackend(Rc<RenderDeviceWebGpu> device, Rc<Image> image,
                                                           bool uploadImage, bool renderTarget) {
    ensureOnRenderThread();
    if (!image)
        return unexpected(GpuError::UnsupportedFormat);
    Internal::ImageBackend* imageBackend = Internal::getBackend(image);

    ImageBackendWebGpu* backend          = static_cast<ImageBackendWebGpu*>(imageBackend);
    if (backend && imageBackend->device()->backend() == RendererBackend::WebGpu)
        return backend;
    auto newBackend = std::make_unique<ImageBackendWebGpu>(device, image.get(), uploadImage, renderTarget);
    if (!newBackend->valid())
        return unexpected(device->valid() ? GpuError::OutOfMemory : GpuError::DeviceLost);
    auto* result = newBackend.get();
    Internal::setBackend(image, newBackend.release());
    return result;
}

ImageBackendWebGpu::ImageBackendWebGpu(Rc<RenderDeviceWebGpu> device, Image* image, bool uploadImage,
                                       bool renderTarget)
    : m_device(std::move(device)), m_image(image) {
    ensureOnRenderThread();
    Size size = image->size();

    wgpu::TextureUsage usage =
        wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst | wgpu::TextureUsage::CopySrc;
    if (renderTarget) {
        usage |= wgpu::TextureUsage::RenderAttachment;
    }

    const wgpu::TextureDescriptor descriptor{
        .usage  = usage,
        .size   = wgpu::Extent3D{ uint32_t(size.x), uint32_t(size.y) },
        .format = wgFormat(Internal::fixPixelType(image->pixelType()), image->pixelFormat()),
    };
    m_texture     = m_device->m_device.CreateTexture(&descriptor);
    m_textureView = m_texture.CreateView();

    if (uploadImage) {
        writeToGpu(m_image->data(), Point{ 0, 0 });
    }
}

void ImageBackendWebGpu::begin(AccessMode mode, Rectangle rect) {
    ensureOnRenderThread();
    if (mode != AccessMode::W) {
        readFromGpu(m_image->data().subrect(rect), rect.p1);
    }
}

void ImageBackendWebGpu::end(AccessMode mode, Rectangle rect) {
    ensureOnRenderThread();
    if (mode != AccessMode::R) {
        writeToGpu(m_image->data().subrect(rect), rect.p1);
    }
}

void ImageBackendWebGpu::invalidate() {
    ensureOnRenderThread();
    m_invalidated = true;
}

void ImageBackendWebGpu::readFromGpu(const ImageData<UntypedPixel>& data, Point origin) {
    ensureOnRenderThread();
    constexpr int wgpuBufferAlignment = 256;
    wgpu::BufferDescriptor bufDesc{};
    bufDesc.usage         = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead;
    int32_t alignedStride = alignUp(data.memoryWidth(), wgpuBufferAlignment);
    bufDesc.size          = alignedStride * data.size.height;
    wgpu::Buffer buffer   = m_device->m_device.CreateBuffer(&bufDesc);

    auto encoder          = m_device->m_device.CreateCommandEncoder();
    wgpu::TexelCopyTextureInfo source{};
    source.texture  = m_texture;
    source.origin.x = origin.x;
    source.origin.y = origin.y;
    source.origin.z = 0;
    source.mipLevel = 0;
    wgpu::TexelCopyBufferInfo destination{};
    destination.buffer             = buffer;
    destination.layout.bytesPerRow = alignedStride;
    wgpu::Extent3D copySize{ uint32_t(data.size.width), uint32_t(data.size.height) };
    encoder.CopyTextureToBuffer(&source, &destination, &copySize);
    wgpu::CommandBuffer commands = encoder.Finish();
    m_device->m_device.GetQueue().Submit(1, &commands);

#ifdef BRISK_EMSCRIPTEN
    wgpu::MapAsyncStatus mapResult;
    bool done = false;
    buffer.MapAsync(wgpu::MapMode::Read, 0, bufDesc.size, wgpu::CallbackMode::AllowSpontaneous,
                    [&mapResult, &done](wgpu::MapAsyncStatus status, wgpu::StringView) {
                        mapResult = status;
                        done      = true;
                    });
    while (!done)
        emscripten_sleep(0);
    if (mapResult == wgpu::MapAsyncStatus::Success) {
        const auto* bufferData =
            reinterpret_cast<const UntypedPixel*>(buffer.GetConstMappedRange(0, bufDesc.size));
        if (bufferData)
            data.copyFrom(
                ImageData<const UntypedPixel>{ bufferData, data.size, alignedStride, data.components });
        buffer.Unmap();
    } else {
        BRISK_LOG_ERROR("WebGPU: mapResult = 0x{:08X}", static_cast<uint32_t>(mapResult));
    }
#else
    auto mapResult = std::make_shared<wgpu::MapAsyncStatus>();
    wgpu::FutureWaitInfo future{};
    future.future = buffer.MapAsync(
        wgpu::MapMode::Read, 0, bufDesc.size, wgpu::CallbackMode::AllowProcessEvents,
        [mapResult](wgpu::MapAsyncStatus status, wgpu::StringView) { *mapResult = status; });
    static bool longTimeout = std::getenv("WGPU_LONG_TIMEOUT");
    auto time               = std::chrono::high_resolution_clock::now();
    //  Timeout is 2 minutes or 5 seconds
    std::chrono::nanoseconds timeout{ longTimeout ? 120'000'000'000 : 5'000'000'000 };
    wgpu::WaitStatus status = m_device->m_instance.WaitAny(1, &future, timeout.count());
    if (status == wgpu::WaitStatus::Success) {
        if (*mapResult == wgpu::MapAsyncStatus::Success) {
            const UntypedPixel* bufferData =
                reinterpret_cast<const UntypedPixel*>(buffer.GetConstMappedRange(0, bufDesc.size));
            BRISK_ASSERT(bufferData);
            if (bufferData) {
                data.copyFrom(
                    ImageData<const UntypedPixel>{ bufferData, data.size, alignedStride, data.components });
            }
            buffer.Unmap();
        } else {
            BRISK_LOG_ERROR("WebGPU: mapResult = 0x{:08X}", static_cast<uint32_t>(*mapResult));
        }
    } else {
        auto dur = std::chrono::high_resolution_clock::now() - time;
        BRISK_LOG_ERROR("WebGPU: WaitAny for MapAsync failed: {:08X} after {} (timeout={})", (uint32_t)status,
                        std::chrono::duration_cast<std::chrono::microseconds>(dur),
                        std::chrono::duration_cast<std::chrono::microseconds>(timeout));
    }
#endif
}

void ImageBackendWebGpu::writeToGpu(const ImageData<UntypedPixel>& data, Point origin) {
    ensureOnRenderThread();
    wgpu::TexelCopyTextureInfo destination;
    destination.texture  = m_texture;
    destination.origin.x = origin.x;
    destination.origin.y = origin.y;
    wgpu::TexelCopyBufferLayout source;
    source.bytesPerRow = data.byteStride;
    wgpu::Extent3D writeSize{ uint32_t(data.size.width), uint32_t(data.size.height) };
    m_device->m_device.GetQueue().WriteTexture(&destination, data.data, data.byteSize(), &source, &writeSize);
}

Rc<RenderDevice> ImageBackendWebGpu::device() const noexcept {
    return m_device;
}
} // namespace Brisk
