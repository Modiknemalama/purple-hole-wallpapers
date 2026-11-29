# Analytic lensing and accretion-disk prototype

Status: prototype specification and standalone helpers; not wired into the renderer yet.
Target branch: \`work/analytic-lensing-disk-prototype\`.

## Decision

The old volumetric raymarch branch stays disabled and is not to be re-enabled. The user intentionally set \`uThick = 0.01\` to avoid its artifacts. Disk thickness will be represented by an analytic density profile and integrated over analytically found ray/annulus intervals. Runtime raymarching is not part of this design.

The first replacement is a **1D impact-parameter deflection LUT + a thin-lens/broken-ray approximation + analytic Gaussian disk integration**. It is an artistic real-time approximation, not a claim of exact Schwarzschild geodesic tracing.

Keep the existing raymarch shader unchanged as the visual reference until the new path is integrated and compared. The final renderer still has two fixed fullscreen passes: scene render to linear HDR RGBA16F, then post-processing.

## 1. One-dimensional lensing LUT

Use geometrized Schwarzschild equations, but keep all radii and impact parameters in the original scene's coordinate units. The legacy material sets `uLens=0.9`; its acceleration term scales as `1.5*uLens`, while the SceneScript shadow calculation uses `b_c=2.598*uLens`. This is consistent with the first-order effective Schwarzschild mass

\[
M_{\mathrm{eff}} = \frac{uLens}{2} = 0.45.
\]

The camera script uses `cameraDistance = 24.0 ± 0.25`, so use a fixed-observer approximation at \(R_o=24\) **scene units**, not \(24M\). This is a compatibility normalization inferred from the legacy shader and shadow formula; the old integrator is still an approximation, not an exact Schwarzschild geodesic solver.

For a static observer at radius \(R_o\), the impact parameter for local ray angle \(\alpha\) relative to the radial direction is

\[
b = \frac{R_o\sin\alpha}{\sqrt{1-2M/R_o}}.
\]

The critical impact parameter is

\[
b_c = 3\sqrt{3}M.
\]

Rays with \(b \le b_c\) are captured and belong to the black-hole shadow. For \(b>b_c\), the turning radius \(r_0\) is the outer solution of

\[
b = \frac{r_0}{\sqrt{1-2M/r_0}}.
\]

The finite-observer angular integrals are evaluated after the substitutions \(x=r_0/r\), \(x=1-t^2\), which remove the integrable endpoint singularity.

For the flat-space reference, compare rays with the same **local angle** \(\alpha\) at the observer. Since

\[
\sin\alpha = \frac{b}{R_o}\sqrt{1-\frac{2M_{\mathrm{eff}}}{R_o}},
\]

the corresponding flat-space angular sweep is

\[
\Phi_{\mathrm{flat}} = \frac{\pi}{2}+\arccos(\sin\alpha).
\]

Therefore the tabulated deflection is

\[
\Delta\phi(b)=\Phi(R_o\rightarrow r_0)+\Phi(r_0\rightarrow\infty)
-\Phi_{\mathrm{flat}}.
\]

Using \(\arccos(b/R_o)\) is incorrect here: \(b\) is the Schwarzschild impact parameter, not the Euclidean impact parameter of a flat ray with the same local launch angle. The distinction matters most near the observer-tangent edge of the LUT. 

The implementation and numerical details are in \`tools/generate_deflection_lut.py\`.

### Table layout

- 2048 single-precision floats.
- Hybrid sampling is logarithmic in b/b_c-1 from the capture threshold to b_split=15 M_eff (6.75 scene units for the current scene), then linear to b_max. This preserves resolution near the photon sphere and near the high-impact observer-tangent region.
- Binary header: <8sII7d> (72 bytes): magic GARG1DLT, version, sample count, mass, observer radius, critical impact, maximum impact, epsilon, split impact and low-range fraction.
- Payload: \`count\` little-endian float32 deflection angles.
- Defaults for the current scene: M_eff=0.45, R_o=24 scene units, b_critical=2.338268590, epsilon=1e-4, b_split=6.75 scene units (15 M_eff), and b_max=24.460618882 scene units (just inside the local tangent limit); 55% of entries are logarithmically allocated near capture.
- The CLI computes b_max from the selected mass and observer radius unless explicitly overridden. Do not hard-code the previous 25.06 value.
- The camera script varies its radius by only ±0.25 scene units. R_o=24 is a fixed-radius approximation; assess the small radius variation in the eventual image comparison. If it is visibly significant, add a radius dimension or regenerate the table for a chosen fixed camera radius.

The shader applies the inverse hybrid coordinate mapping, samples two neighboring texels with \`texelFetch\` and performs manual interpolation. This avoids requiring linear-filter support for the LUT format. The runtime must still check sampled-image support for the chosen Vulkan format.

### Important limitation

A 1D deflection table gives the total bending angle as a function of impact parameter. It does **not** encode the complete radial trajectory \(r(\phi)\), so it cannot reproduce every strongly lensed far-side disk crossing exactly. The initial prototype concentrates the bending at the ray's closest-approach region (a two-segment broken ray): incoming segment, then outgoing segment rotated around the ray's angular-momentum axis by \(\Delta\phi\).

This is deliberately a low-cost screen-space/analytic approximation. If A/B images show that the far-side disk or multiple winding images are insufficient, the next escalation is a trajectory LUT such as a 2D \(U(b,\phi)\) table—not a return to runtime raymarching.

## 2. Analytic disk thickness

Use a radial annulus with inner radius \(R_{in}\) and outer radius \(R_{out}\). The vertical density profile is

\[
\rho(r,y)=D(r,\varphi,t)\exp\left(-1.4\frac{y^2}{H(r)^2}\right),
\]

where \(D\) is the procedural radial/azimuthal density and \(H(r)\) is the scale height. Start from the old visual profile \(H(r)=H_0+H_1r\), but expose it as a new independent scene parameter. Do not reuse the old \`uThick > 0.01\` branch or its step-size behavior.

For a locally constant \(D\) and \(H\) over a straight segment, with \(y(s)=y_0+s d_y\), define \(\sigma=H/\sqrt{2.8}\). The exact column density is

\[
C = D\frac{\sigma\sqrt{\pi/2}}{|d_y|}
\left[
\operatorname{erf}\left(\frac{y_1}{\sqrt{2}\sigma}\right)
-\operatorname{erf}\left(\frac{y_0}{\sqrt{2}\sigma}\right)
\right].
\]

For nearly horizontal or extremely short segments, use the stable limit \(C\approx D\,e^{-1.4y_m^2/H^2}\Delta s\). The helper \`scene/shaders/singularity/analytic_disk.glsl\` implements this integral using a fast erf approximation.

Find the segment intervals inside the cylindrical annulus by solving the quadratic intersections with \(R_{in}\) and \(R_{out}\). A line can produce at most two annulus intervals. Evaluate \(D\) and \(H\) at each interval midpoint, then integrate the vertical Gaussian analytically over the full interval. This is a fixed number of analytic intersections/evaluations, not a raymarch loop.

Convert column density to optical depth and opacity:

\[
\tau = \kappa C,\qquad A=1-e^{-\tau}.
\]

For a homogeneous segment, use its source function \(S=j/\kappa\) and front-to-back compositing:

\[
L_{segment}=S(1-e^{-\tau}),\qquad
C_{out}=C_{in}+T_{in}L_{segment},\qquad
T_{out}=T_{in}e^{-\tau}.
\]

This removes dependence on arbitrary ray step length and prevents a thin disk from being skipped between samples.

## 3. Procedural appearance

Keep the existing visual language, but evaluate procedural detail only at analytic interval locations:

- retain radial temperature/color profile and the existing noise/groove character;
- retain differential rotation \(\omega(r)\) as a radial function, with smooth interpolation if split into bands;
- add sparse elongated filaments/ribbons and low-density gaps to break the uniform flat-plane appearance;
- separate the bright optically dense core from a wider, dimmer atmosphere;
- add upper/lower haze only as a distinct low-opacity component, not as duplicated opaque disks;
- keep the existing post-processing pass separate.

The first implementation should use one core disk layer. Add atmosphere/filaments only after the analytic core has stable geometry and compositing.

## 4. Integration order

1. Preserve the current shader and current scene parameters as the reference.
2. Port the new helper into the eventual Vulkan GLSL 450 shader path; do not mix this with the API conversion of the old shader.
3. Generate and load the 1D LUT as a sampled 1D image or buffer; validate format support on the target GPU.
4. Build the two-segment bent ray from the impact parameter and LUT deflection.
5. Solve incoming/outgoing ray-segment intersections with the disk annulus.
6. Apply analytic Gaussian column integration and optical-depth compositing.
7. Compare screenshots at identical camera/time/resolution. Inspect the photon ring, near/far disk crossings, disk thickness, edges, grazing angles and temporal stability.
8. Only after visual approval, remove the old runtime raymarch path from the target renderer.

## 5. Acceptance criteria

- No runtime raymarch loop is used for lensing or disk thickness.
- The old \`uThick\` threshold and step-size reduction are not reused.
- The 1D LUT is finite, ordered by impact parameter, and interpolates without requiring filtered texture sampling.
- \(b\le b_c\) is handled as capture/shadow, not as an ordinary LUT sample.
- Analytic disk integration remains stable for \(d_y\rightarrow0\), very short segments, and rays grazing the disk.
- At most two annulus intervals are processed per straight ray segment.
- Opacity is based on optical depth, not a fixed per-step alpha.
- Existing post-processing remains a separate pass.
- Screenshot A/B and GPU timings are recorded before replacing the reference path.

## 6. Current verification

The earlier 2048-entry / eleven-test result belongs to the original \(M=1, R_o=24M\) table and is superseded by this coordinate audit. The corrected generator and regression tests have been updated on the coordinate-fix branch, but the repository test suite has **not** yet been executed for this revision. An independent numerical spot-check of the corrected equations at 2048 entries and 1000 interpolation points produced a maximum interpolation error of approximately 0.000138 rad; this is not a substitute for running the checked-in tests.

The GLSL helper has not yet been compiled: \`glslangValidator\` and \`spirv-val\` were not available in the current editing environment. It is an include fragment without its own \`#version\` or entry point and must be compiled through the eventual Vulkan GLSL 450 scene shader.
