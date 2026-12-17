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
#include <brisk/graphics/NativeWindowHandle.hpp>

#include "WindowRenderTarget.hpp"

namespace Brisk {

status<GpuError> WindowRenderTargetWebGpu::createSurface(const NativeWindow* window) {
    ensureOnRenderThread();
    const char* selector = window->getHandle().canvasSelector();
    if (!selector)
        return unexpected(GpuError::UnsupportedFormat);
    wgpu::EmscriptenSurfaceSourceCanvasHTMLSelector canvas{};
    canvas.selector = selector;
    wgpu::SurfaceDescriptor descriptor{};
    descriptor.nextInChain = &canvas;
    m_surface              = m_device->m_instance.CreateSurface(&descriptor);
    if (!m_surface)
        return unexpected(GpuError::UnsupportedFormat);
    return {};
}

} // namespace Brisk
