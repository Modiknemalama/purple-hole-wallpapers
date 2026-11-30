# GARGANTUA 1D LUT binary formats

Status: version-1 CPU file contract and strict Python readers are implemented. The native C++ loader and Vulkan image upload are not implemented yet.

## Common rules

- Every multi-byte field is little-endian.
- Header integers are unsigned 32-bit values.
- Header physical/material parameters are IEEE-754 binary64 (float64).
- Texture payload samples are IEEE-754 binary32 (float32).
- Files are tightly packed. There is no implicit C/C++ struct padding and no alignment bytes between fields.
- The complete file must be exactly header_size + payload_size bytes. Reject truncated files and trailing bytes.
- Reject an unknown magic or version, invalid dimensions/metadata, and every NaN/Inf or negative payload value.
- Header bytes are CPU metadata only. Upload only the decoded sample payload to Vulkan.
- The canonical executable validator is tools/lut_binary.py; regression tests are in tools/tests/test_lut_binary.py.

Read binary fields explicitly. Do not reinterpret a file header through a native C++ struct or assume that a mapped file offset is aligned for double/float. A C++ reader should bounds-check the expected size before decoding and use explicit little-endian conversion (or an explicitly constrained little-endian host path).

## 1. Schwarzschild deflection table — GARG1DLT

Generator: tools/generate_deflection_lut.py

| Byte offset | Type | Field | Meaning |
|---:|---|---|---|
| 0 | 8 bytes | magic | ASCII GARG1DLT |
| 8 | uint32 | version | Must equal 1 |
| 12 | uint32 | count | Number of float32 samples; minimum 16 |
| 16 | float64 | mass | Effective Schwarzschild mass |
| 24 | float64 | observer_radius | Static observer radius |
| 32 | float64 | b_critical | Critical impact, expected 3*sqrt(3)*mass |
| 40 | float64 | b_max | Last tabulated impact; strictly inside local tangent limit |
| 48 | float64 | epsilon | First impact offset from critical value |
| 56 | float64 | b_split | Logarithmic/linear table split |
| 64 | float64 | low_fraction | Fraction of texel domain assigned to logarithmic region |

Header format: <8sII7d>; fixed size: **72 bytes**.

Payload begins at byte 72 and contains exactly count little-endian float32 angular deflections in **radians**. Total file size:

~~~text
72 + count * 4
~~~

Default table: 2048 entries, **8264 bytes**.

### Recovering the impact coordinate

The table does not store a separate impact value per sample. Its impact positions are deterministic from the header and the sample index.

For sample index i:

~~~text
u = i / (count - 1)

if u <= low_fraction:
    t = u / low_fraction
    delta_split = b_split / b_critical - 1
    delta = epsilon * exp(t * log(delta_split / epsilon))
    b_i = b_critical * (1 + delta)
else:
    t = (u - low_fraction) / (1 - low_fraction)
    b_i = b_split + (b_max - b_split) * t
~~~

At runtime, invert this mapping to obtain normalized u for the requested impact, then manually interpolate adjacent float32 samples:

~~~text
texel = clamp(u, 0, 1) * (count - 1)
i0 = floor(texel)
i1 = min(i0 + 1, count - 1)
f = fract(texel)
deflection = mix(values[i0], values[i1], f)
~~~

This matches lookup_coordinate() / interpolate_table() in the generator and gargSampleDeflectionLut() in the GLSL include. Impacts at or below the critical boundary must be handled as capture/shadow **before** table sampling. Do not use the endpoint clamp to turn a captured ray into a visible ray.

Current default physical metadata is mass=0.45, observer_radius=24.0, b_critical≈2.338268590, b_split=6.75; the 1D table stores total deflection angle and is not a full geodesic trajectory.

## 2. Disk material profile — GARG1DMT

Generator: tools/generate_disk_material_lut.py

| Byte offset | Type | Field | Meaning |
|---:|---|---|---|
| 0 | 8 bytes | magic | ASCII GARG1DMT |
| 8 | uint32 | version | Must equal 1 |
| 12 | uint32 | count | Number of radial RGBA entries; minimum 16 |
| 16 | uint32 | angle_samples | Azimuthal averaging samples; minimum 8 |
| 20 | uint32 | phase_samples | Temporal phase averaging samples; minimum 4 |
| 24 | float64 | seed | Procedural material seed |
| 32 | float64 | color_mix | Legacy scene material color-mix parameter |
| 40 | float64 | rin | Inner disk radius |
| 48 | float64 | rout | Outer disk radius; greater than rin |
| 56 | float64 | height_base | Gaussian scale-height base |
| 64 | float64 | height_slope | Nonnegative radial scale-height slope |
| 72 | float64 | alpha_scale | Legacy surface alpha scale |
| 80 | float64 | max_alpha | Surface alpha clamp; strictly between 0 and 1 |

Header format: <8sIIII8d>; fixed size: **88 bytes**.

Payload begins at byte 88 and contains count RGBA entries. Each entry is four consecutive little-endian float32 channels:

| Channel | Meaning |
|---|---|
| R | Effective Gaussian extinction K(r) |
| G | Mean base source radiance S0.r |
| B | Mean base source radiance S0.g |
| A | Mean base source radiance S0.b |

Total file size:

~~~text
88 + count * 4 channels * 4 bytes
~~~

Default profile: 128 entries, **2136 bytes**. Default averaging uses 128 angular samples and 64 phase samples per radius.

### Recovering the radius coordinate

No radius is stored per entry. Entries are uniformly distributed between rin and rout, inclusive:

~~~text
r_i = rin + (rout - rin) * i / (count - 1)
~~~

Runtime sampling:

~~~text
u = clamp((radius - rin) / (rout - rin), 0, 1)
texel = u * (count - 1)
i0 = floor(texel)
i1 = min(i0 + 1, count - 1)
f = fract(texel)
material = mix(entries[i0], entries[i1], f)
~~~

This matches interpolate_profile() in Python and gargSampleDiskMaterialLut() in GLSL. The scale height is evaluated separately as H(r) = height_base + height_slope * r.

K(r) already incorporates the radial mean-density scale and normalization for the vertical Gaussian. Do not multiply it by another averaged density factor. At each quadrature node:

~~~text
delta_tau = K(r) * effective_gaussian_path_weight
source = S0(r) * directional_beaming_and_tint_ratio
L += T * source * (1 - exp(-delta_tau))
T *= exp(-delta_tau)
~~~

Directional correction changes source radiance only. It must not change K, optical depth or transmittance.

## Vulkan upload contract

The intended initial representation is two 1D sampled images:

| File | Vulkan format | Texels | GLSL sampler |
|---|---|---:|---|
| GARG1DLT | VK_FORMAT_R32_SFLOAT | count | sampler1D |
| GARG1DMT | VK_FORMAT_R32G32B32A32_SFLOAT | count | sampler1D |

- Validate the complete file on CPU before allocating or uploading a GPU resource.
- Strip the header; upload only the contiguous float32 payload.
- Query physical-device image-format support for 1D optimal-tiled images with sampled and transfer-destination usage. Also check maxImageDimension1D.
- Check sampled-image and transfer-destination format features for the selected formats. Do not silently substitute a format whose interpretation changes the channel layout or precision.
- Use manual texelFetch interpolation as in the current helper. Linear filtering is not required by these sampling functions; a nearest sampler is sufficient if the descriptor path uses a combined image sampler.
- Transition the image from transfer-destination to shader-read-only layout before descriptor use. Keep the image, memory, view and sampler alive for as long as any in-flight frame can read them.
- Load/generate the files once during initialization, not per frame.
- Preserve float32 first. Half-float conversion is a later measured optimization and needs numerical plus visual A/B validation.

The exact descriptor set/binding numbers and upload owner belong to the native renderer design; do not infer them from this file format.

## Reject these files before GPU upload

At minimum reject:

- truncated header or payload, and any trailing bytes;
- wrong magic or unsupported version;
- count below the format minimum or a payload-size mismatch;
- non-finite header parameters or payload values;
- negative deflection samples, extinction or source-radiance channels;
- invalid impact domain, radius range, Gaussian height or alpha parameters.

The strict reference implementation currently performs these checks in decode_deflection_lut() and decode_disk_material_lut(). Its tests deliberately mutate header and payload bytes to ensure malformed files fail instead of reaching a texture upload.

## Implementation boundary

This document and the Python decoder define a version-1 CPU contract. They do **not** implement a C++ loader, Vulkan image creation, descriptors or shader callsites. The next native integration must read this document and mirror its validation before uploading assets. Do not commit generated binary LUT files until the renderer has a clear asset path and the generated defaults have been checked against the exact runtime parameter block.

 
## Native integration availability checkpoint — 2026-11-30

All six currently published GitHub branches were inspected recursively. None contains C/C++ source files or an application build entry point, and the known `integration/upstream-azpepoze-dbc43d6` branch is not published. Consequently this document remains a binary-format contract plus strict Python reference reader; there is no C++ decoder or Vulkan upload implementation to audit yet.

The latest observed PR #2 CI is [run #42](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46464614242): 46 Python tests passed, the Vulkan 1.2 include fixture compiled, and `spirv-val` passed. No native binary has been loaded, no GPU resource has been allocated, and no format-support result for the user's RX 5600 XT has been collected. Preserve the existing requirement: parse and validate the entire file and all payload values before any future Vulkan allocation.


## Native source access clarification — 2026-11-30

This document's statement that no C++ reader or Vulkan upload exists refers to the published analytic prototype revision inspected here. The user confirms that the overall project already contains the imported native C++20/xmake source tree locally, but that integration branch is not published. The exact merged local tree has not yet been inspected, so the presence/absence of a C++ LUT reader inside it remains to be verified rather than inferred. Once accessible, implement the readers in that existing runtime and test structure; do not create a separate demo or re-import upstream.
