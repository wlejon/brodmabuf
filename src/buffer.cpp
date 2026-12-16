#include "brodmabuf/buffer.h"

#include <sys/stat.h>
#include <sys/types.h>
#include <algorithm>

namespace brodmabuf {

DmaBufPlane DmaBufPlane::dup() const {
    return DmaBufPlane(fd.dup(), stride, offset, size);
}

DmaBufAttributes DmaBufAttributes::dup() const {
    DmaBufAttributes copy;
    copy.width = width;
    copy.height = height;
    copy.drm_format = drm_format;
    copy.modifier = modifier;
    copy.planes.reserve(planes.size());
    for (const auto& plane : planes) {
        copy.planes.push_back(plane.dup());
    }
    return copy;
}

bool DmaBufAttributes::is_valid() const noexcept {
    if (width == 0 || height == 0) return false;
    if (drm_format == DRM_FORMAT_INVALID) return false;
    if (planes.empty() || planes.size() > kMaxPlanes) return false;

    uint32_t min_planes = drm_format_plane_count(drm_format);
    if (min_planes != 0 && planes.size() < min_planes) {
        return false;
    }
    const bool is_linear_or_implicit =
        (modifier == DRM_FORMAT_MOD_LINEAR || modifier == DRM_FORMAT_MOD_INVALID);
    if (is_linear_or_implicit && min_planes != 0) {
        if (planes.size() != min_planes) {
            return false;
        }
    }

    for (size_t i = 0; i < planes.size(); ++i) {
        const auto& plane = planes[i];
        if (!plane.fd.valid()) return false;
        if (plane.stride == 0) return false;
        if (is_linear_or_implicit) {
            uint32_t min_stride = calculate_min_stride(drm_format, width, i);
            if (min_stride == UINT32_MAX || (min_stride != 0 && plane.stride < min_stride)) return false;
            uint64_t min_plane_sz =
                calculate_min_plane_size(drm_format, width, height, i, plane.stride);
            if (min_plane_sz == UINT64_MAX) return false;
            if (static_cast<uint64_t>(plane.offset) > UINT64_MAX - min_plane_sz) return false;
            if (plane.size > 0) {
                if (plane.offset >= plane.size) return false;
                if (min_plane_sz > plane.size - plane.offset) return false;
            }
        } else if (plane.size > 0) {
            if (plane.offset >= plane.size) return false;
        }
    }

    return true;
}

bool DmaBufAttributes::is_disjoint() const noexcept {
    if (planes.size() <= 1) return false;
#if defined(_WIN32)
    // Windows file descriptors carry no inode identity to compare, and there
    // are no DMA-BUFs to describe there anyway.
    return false;
#else

    struct stat first_stat{};
    if (fstat(planes[0].fd.get(), &first_stat) != 0) {
        return false;
    }

    for (size_t i = 1; i < planes.size(); ++i) {
        struct stat st{};
        if (fstat(planes[i].fd.get(), &st) != 0) {
            return false;
        }
        if (st.st_ino != first_stat.st_ino || st.st_dev != first_stat.st_dev) {
            return true;
        }
    }

    return false;
#endif
}

uint64_t DmaBufAttributes::total_size() const noexcept {
    if (planes.empty()) return 0;

    auto sat_add = [](uint64_t a, uint64_t b) noexcept -> uint64_t {
        return (a > UINT64_MAX - b) ? UINT64_MAX : (a + b);
    };

    bool disjoint = is_disjoint();
    if (disjoint) {
        uint64_t sum = 0;
        for (size_t i = 0; i < planes.size(); ++i) {
            uint64_t plane_sz = planes[i].size > 0
                ? planes[i].size
                : calculate_min_plane_size(drm_format, width, height, i, planes[i].stride);
            sum = sat_add(sum, plane_sz);
        }
        return sum;
    }

    // Single buffer shared by all planes
    uint64_t max_span = 0;
    for (size_t i = 0; i < planes.size(); ++i) {
        uint64_t min_p_size = calculate_min_plane_size(drm_format, width, height, i, planes[i].stride);
        uint64_t plane_end = sat_add(static_cast<uint64_t>(planes[i].offset), min_p_size);
        if (planes[i].size > 0 && planes[i].size > plane_end) {
            plane_end = planes[i].size;
        }
        max_span = std::max(max_span, plane_end);
    }
    return max_span;
}

uint32_t calculate_min_stride(uint32_t drm_format, uint32_t width, size_t plane) noexcept {
    uint32_t h_sub = 1;
    uint32_t v_sub = 1;
    if (!drm_format_plane_subsampling(drm_format, plane, &h_sub, &v_sub)) {
        return 0;
    }

    uint64_t plane_width = (static_cast<uint64_t>(width) + h_sub - 1) / h_sub;
    auto clamp_u32 = [](uint64_t v) -> uint32_t {
        return v > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(v);
    };
    uint32_t bpp = drm_format_bytes_per_pixel(drm_format);
    if (bpp > 0) {
        return clamp_u32(plane_width * bpp);
    }

    switch (drm_format) {
        case DRM_FORMAT_NV12:
        case DRM_FORMAT_NV21:
        case DRM_FORMAT_NV16:
        case DRM_FORMAT_NV61:
        case DRM_FORMAT_NV24:
        case DRM_FORMAT_NV42:
            return (plane == 0) ? width : clamp_u32(plane_width * 2);

        case DRM_FORMAT_YUV410:
        case DRM_FORMAT_YVU410:
        case DRM_FORMAT_YUV411:
        case DRM_FORMAT_YVU411:
        case DRM_FORMAT_YUV420:
        case DRM_FORMAT_YVU420:
        case DRM_FORMAT_YUV422:
        case DRM_FORMAT_YVU422:
        case DRM_FORMAT_YUV444:
        case DRM_FORMAT_YVU444:
            return (plane == 0) ? width : clamp_u32(plane_width);

        case DRM_FORMAT_P010:
        case DRM_FORMAT_P012:
        case DRM_FORMAT_P016:
            return (plane == 0) ? clamp_u32(static_cast<uint64_t>(width) * 2) : clamp_u32(plane_width * 4);

        default:
            return 0;
    }
}

uint64_t calculate_min_plane_size(uint32_t drm_format, [[maybe_unused]] uint32_t width, uint32_t height,
                                 size_t plane, uint32_t stride) noexcept {
    uint32_t h_sub = 1;
    uint32_t v_sub = 1;
    if (!drm_format_plane_subsampling(drm_format, plane, &h_sub, &v_sub)) {
        return 0;
    }

    uint64_t plane_height = (static_cast<uint64_t>(height) + v_sub - 1) / v_sub;
    if (stride > 0 && plane_height > UINT64_MAX / stride) {
        return UINT64_MAX;
    }
    return static_cast<uint64_t>(stride) * plane_height;
}

}  // namespace brodmabuf
