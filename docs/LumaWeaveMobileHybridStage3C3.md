# Stage 3C.3

464179f6a42aeca75d5491d99e7303614dd8567d adds shared Metal/Vulkan clear and scatter kernels mapping compact SDF results to dense pixel-indexed 32-byte records. Screen UV/status remains in original texture. Clear before scatter; source indices must be unique, count clamped and capacities validated. No final source selection, shading or RHI dispatch yet. No builds/tests or main merge. Next: checked clear/scatter dispatch and radiance resolve.
