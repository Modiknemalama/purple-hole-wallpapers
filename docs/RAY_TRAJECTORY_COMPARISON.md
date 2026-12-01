# CPU trajectory comparison: legacy ODE vs analytic broken ray

Date: 2026-12-01  
Scope: the fixed reference camera/material in \`scene/materials/singularity/raymarch.json\`, with the original fragment shader in \`scene/shaders/singularity/raymarch.frag\`.

## Purpose

The three-image disk A/B showed that reducing Gaussian height or disabling the two artistic ring accents does not remove the lower front/back merge. This comparison checks the next hypothesis directly: whether the incoming and outgoing disk-plane crossings are in the same places in the original numerical trajectory and in the current two-segment analytic approximation.

The CPU diagnostic is \`tools/compare_ray_trajectories.py\`; its tests are \`tools/tests/test_trajectory_comparison.py\`. The existing workflow already runs \`python3 -m unittest discover -s tools/tests -v\`, so these become a display/GPU-independent CI gate.

Run locally:

\`\`\`bash
python3 tools/compare_ray_trajectories.py
python3 tools/compare_ray_trajectories.py --csv /tmp/garg-ray-trajectory.csv
python3 -m unittest tools.tests.test_trajectory_comparison -v
\`\`\`

## Algorithms compared

### Legacy reference

The CPU implementation mirrors the active operations in \`raymarch.frag\` and uses the committed preset values:

- Observer: \`(19.8, 3.84, -13.57)\`, radius about 24.3091.
- \`uLens=0.9\`, \`uSteps=80\`, \`uThick=0.01\`, \`uDiskOut=10.8\`.
- At each iteration: compute radius and update \`minR\`; test capture/escape; compute the same variable \`dt\`; evaluate \`acc=-1.5*h2*p/(r^5)\`; update velocity first and position second; then linearly interpolate a disk-plane hit when \`prev.y*p.y < 0\`.
- Because the checked-in \`uThick\` is exactly 0.01, the legacy \`uThick > 0.01\` volume-step branch is inactive. This diagnostic intentionally compares the active plane-crossing surface and does not revive that volume march.

The step limit is preserved exactly. Reaching 80 iterations is reported as \`step_limit\`, not silently relabelled as capture or escape.

### Current analytic reference

The diagnostic reproduces \`gargBuildBrokenRay()\`:

1. Compute the Schwarzschild impact parameter at the finite observer.
2. Keep the incoming Euclidean straight ray until its Euclidean closest point.
3. Evaluate the same finite-observer Schwarzschild deflection function used by \`generate_deflection_lut.py\`.
4. Rotate the direction once around the orbital-plane normal and continue along one outgoing straight line.
5. Find the disk-plane crossings of those two segments.

For isolating path geometry, the comparison evaluates the generator's deflection function directly rather than sampling the float32 LUT texture. This deliberately removes texture interpolation as a cause; the LUT interpolation has its own existing unit tests. The CPU reference uses Python double precision, so it is a reproducible mathematical diagnostic, not a bit-for-bit emulation of GPU float arithmetic.

## Initial fixed-ray results

The selected UVs use the committed camera projection, screen offset and roll. A disk crossing is reported by its cylindrical XZ radius at the mid-plane \`y=0\`. Values are in scene units.

| UV | Impact b | Legacy stop / steps | Legacy minR | Schwarzschild r₀ | Current Euclidean bend radius | Legacy disk crossings | Broken-ray crossings |
|---|---:|---|---:|---:|---:|---|---|
| (0.620, 0.440) | 3.629852 | step limit / 80 | 3.008190 | 3.046966 | 3.562023 | 7.2601, 10.6030 | 7.2886, 7.2655 |
| (0.625, 0.425) | 3.741103 | step limit / 80 | 3.124226 | 3.164757 | 3.671196 | 8.6471, 10.1266 | 8.6665, 7.2731 |
| (0.610, 0.550) | 3.545036 | step limit / 80 | 2.923482 | 2.956659 | 3.478793 | 3.9341 | none |
| (0.600, 0.600) | 4.678627 | escaped / 75 | 4.078982 | 4.138787 | 4.591201 | 8.2842 | 7.1787 |
| (0.500, 0.400) | 9.355582 | escaped / 67 | 8.721838 | 8.868151 | 9.180762 | 9.1706 | 9.4284 |
| (0.630, 0.500) | 2.338638 | step limit / 80 | 1.483769 | 1.364040 | 2.294937 | none | none |

The first two rows are the decisive grazing/double-crossing examples:

- At (0.620, 0.440), the incoming crossing is close: 7.2601 vs 7.2886 (difference 0.0285).
- The far-side crossing is not: 10.6030 vs 7.2655 (difference 3.3375). The two broken-ray crossings almost collapse to the same radius.
- At (0.625, 0.425), the far-side error is about 2.8535 scene units.
- At (0.610, 0.550), the legacy path reaches the inner part of the annulus at r=3.9341, while the two-segment path misses the annulus plane crossing entirely.

This is consistent with the screenshot's broad lower bridge: the analytic path places near/far disk intersections together instead of preserving the separated radii that the original trajectory produces.

## Pericenter mismatch

For the first ray, the old numerical path reaches \`minR=3.0082\`, close to the Schwarzschild outer turning radius \`r₀=3.0470\` for the same impact parameter. The new helper, however, bends at the Euclidean closest point \`B=3.5620\`. Its error relative to that turning radius is about 0.515 scene units.

The analytic shader already computes the Schwarzschild turning radius for its artistic ring Gaussian terms, but it does not use this radius to construct the outgoing path. Correcting only the reported ring coordinate therefore does not correct the trajectory or the far-side disk crossing.

## Angle versus path shape

For the weak-field control rays that complete the legacy loop and satisfy its escape condition, the final legacy direction and the new generator's total deflection agree within approximately 0.02 radians in the sampled set. This distinction matters: a reasonably close total bend angle does not guarantee a correct path between the observer and the outgoing asymptote, and disk intersections depend on that intermediate path shape.

The near-critical sample (0.630, 0.500) has impact just above the Schwarzschild critical value. The analytic helper classifies it as escaping and produces a large deflection, while the legacy 80-step loop has not reached its escape test by the iteration limit. This is a finite-step limitation of the legacy visual reference, not evidence that the old shader captured the ray.

## Conclusion and next implementation

The current analytic defect is not primarily the deflection angle. The one-bend Euclidean path has the wrong pericenter location and cannot reproduce the radial progression of the far-side leg. A single total-deflection value per impact parameter is insufficient to reconstruct the disk crossing locations.

The next bounded replacement should represent the trajectory's radial coordinate as a function of impact parameter and accumulated orbital angle (or an equivalent normalized trajectory coordinate), with ingoing and outgoing branches handled consistently. For a central-force path the trajectory remains planar; disk-plane crossing angles can be derived geometrically, then the radial profile can be sampled at those angles. This supports accurate near/far annulus intersections without restoring the old per-pixel gravitational ODE loop.

Before wiring such a profile into GLSL:

1. Generate a CPU trajectory table from the same orbit equation used for GARG1DLT, including the finite observer boundary and enough angular range around the critical impact domain.
2. Compare table-interpolated radius and disk-plane crossing radii against the 80-step legacy corpus, and separately against a high-resolution CPU ODE reference to distinguish legacy step-size error from the target metric.
3. Add interpolation/convergence bounds and explicit handling for captured/near-critical rays whose legacy reference reaches the 80-step cap.
4. Only then add the small shader lookup and preserve ordered disk transfer. Do not restore the full scene raymarch or the legacy disk-volume march.

This audit documents a measured path mismatch. It does not claim that a new trajectory LUT has already been implemented or that the visual defect has been fixed.


## Automated verification

Code/test commit 248d294b33bb63c09e40b162dc667b7ef20c7ba3 passed GitHub Actions run [#46735957737](https://github.com/Modiknemalama/purple-hole-wallpapers/actions/runs/46735957737). The run completed with all 39 workflow steps successful. The Python reference step executed 62 tests in 11.501 seconds; all passed. C++ LUT readers/uploaders, GLSL/SPIR-V, Xlib/Vulkan harnesses, HDR target and Scene→HDR→Post probe checks also passed.

The run validates the CPU comparator and existing build contracts. It does not execute the GPU trajectory profile or establish visual acceptance on the RX 5600 XT.
