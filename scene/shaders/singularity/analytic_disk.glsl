// GARGANTUA-Δ9 analytic lensing / disk helpers.
// Include from a Vulkan GLSL 450 fragment shader after declaring sampler bindings.
// This file intentionally has no #version, entry point, or descriptor declarations.

const float GARG_PI = 3.14159265358979323846;
const float GARG_SQRT_TWO = 1.41421356237309504880;
const float GARG_SQRT_PI_OVER_TWO = 1.25331413731550025121;

// Winitzki approximation to erf. Maximum absolute error is about 1.3e-4.
// GLSL has no core erf(), and this is sufficient for a stylized disk profile.
float gargErf(float x)
{
    const float a = 0.147;
    float x2 = x * x;
    float inner = -x2 * (4.0 / GARG_PI + a * x2) / (1.0 + a * x2);
    float magnitude = sqrt(max(0.0, 1.0 - exp(inner)));
    return (x < 0.0) ? -magnitude : magnitude;
}

// Samples a 1D table with a hybrid coordinate: logarithmic near the critical
// impact parameter, then linear toward the observer's tangent domain. The
// texture stores one float per texel.
// The caller must handle impact <= bCritical as capture/shadow before calling.
float gargSampleDeflectionLut(
    sampler1D deflectionLut,
    float impact,
    float bCritical,
    float bSplit,
    float bMax,
    float epsilon,
    float lowFraction)
{
    int count = textureSize(deflectionLut, 0);
    if (count < 2)
        return 0.0;

    // Values beyond the final tabulated impact clamp to the endpoint. The
    // runtime should separately reject rays outside the local tangent domain.
    float clampedImpact = clamp(
        impact, bCritical * (1.0 + epsilon), bMax
    );
    float u;
    if (clampedImpact <= bSplit)
    {
        float delta = max(clampedImpact / bCritical - 1.0, epsilon);
        float deltaSplit = bSplit / bCritical - 1.0;
        float t = log(delta / epsilon) / max(log(deltaSplit / epsilon), 1.0e-6);
        u = clamp(t, 0.0, 1.0) * lowFraction;
    }
    else
    {
        float t = (clampedImpact - bSplit) / max(bMax - bSplit, 1.0e-6);
        u = lowFraction + clamp(t, 0.0, 1.0) * (1.0 - lowFraction);
    }

    float texel = u * float(count - 1);
    int i0 = int(floor(texel));
    int i1 = min(i0 + 1, count - 1);
    float f = fract(texel);
    float a = texelFetch(deflectionLut, i0, 0).r;
    float b = texelFetch(deflectionLut, i1, 0).r;
    return mix(a, b, f);
}

// Radial material profile format: R=effective Gaussian extinction K(r),
// GBA=mean base source radiance S0.rgb. The profile is generated offline.
// Manual interpolation avoids requiring a linear-filterable LUT format.
vec4 gargSampleDiskMaterialLut(
    sampler1D diskMaterialLut,
    float radius,
    float innerRadius,
    float outerRadius)
{
    int count = textureSize(diskMaterialLut, 0);
    if (count < 2 || outerRadius <= innerRadius)
        return vec4(0.0);

    float u = clamp(
        (radius - innerRadius) / (outerRadius - innerRadius),
        0.0, 1.0
    );
    float texel = u * float(count - 1);
    int i0 = int(floor(texel));
    int i1 = min(i0 + 1, count - 1);
    float f = fract(texel);
    vec4 a = texelFetch(diskMaterialLut, i0, 0);
    vec4 b = texelFetch(diskMaterialLut, i1, 0);
    return mix(a, b, f);
}
// Impact parameter measured by a static observer in Schwarzschild coordinates.
// rayDirection must be normalized and point toward the black hole.
float gargImpactParameter(vec3 observerPosition, vec3 rayDirection, float mass)
{
    float radius = length(observerPosition);
    float sinAlpha = length(cross(observerPosition / max(radius, 1.0e-6), rayDirection));
    float lapse = sqrt(max(1.0e-5, 1.0 - 2.0 * mass / max(radius, 1.0e-5)));
    return radius * sinAlpha / lapse;
}

vec3 gargRotateAroundAxis(vec3 value, vec3 axis, float angle)
{
    vec3 n = normalize(axis);
    float c = cos(angle);
    float s = sin(angle);
    return value * c + cross(n, value) * s + n * dot(n, value) * (1.0 - c);
}

// Background is viewed along the ray's outgoing asymptotic direction after
// lensing. Direct/non-lensed rays retain their incoming camera direction.
// Captured rays return before the background is evaluated by the Scene shader.
vec3 gargSelectBackgroundDirection(
    int rayStatus,
    vec3 incomingDirection,
    vec3 outgoingDirection)
{
    return rayStatus == 1 ? outgoingDirection : incomingDirection;
}

// Thin-lens approximation: retain the incoming straight segment up to its
// Euclidean closest approach, then rotate the outgoing direction by the LUT
// deflection around the orbital-plane normal. This is intentionally not an
// exact geodesic; the full limitation is documented in ANALYTIC_LENSING_DISK.md.
int gargBuildBrokenRay(
    vec3 observerPosition,
    vec3 rayDirection,
    float mass,
    float bCritical,
    float bSplit,
    float bMax,
    float epsilon,
    float lowFraction,
    sampler1D deflectionLut,
    out vec3 turnPoint,
    out vec3 outgoingDirection,
    out float impact,
    out float deflection)
{
    turnPoint = observerPosition;
    outgoingDirection = rayDirection;
    impact = 0.0;
    deflection = 0.0;

    float radius = length(observerPosition);
    if (radius <= 2.0 * mass || dot(rayDirection, -observerPosition / max(radius, 1.0e-6)) <= 0.0)
        return 0;

    impact = gargImpactParameter(observerPosition, rayDirection, mass);
    if (impact <= bCritical)
        return 2;

    float closestT = -dot(observerPosition, rayDirection);
    if (closestT <= 0.0)
        return 0;

    vec3 angularMomentum = cross(observerPosition, rayDirection);
    float angularMomentumLength = length(angularMomentum);
    if (angularMomentumLength < 1.0e-6)
        return 0;

    turnPoint = observerPosition + rayDirection * closestT;
    deflection = gargSampleDeflectionLut(
        deflectionLut, impact, bCritical, bSplit, bMax, epsilon, lowFraction
    );
    outgoingDirection = normalize(gargRotateAroundAxis(
        rayDirection, angularMomentum / angularMomentumLength, deflection
    ));
    return 1;
}

// Length of the incoming straight leg up to its Euclidean closest approach.
// Captured rays retain this near-side segment so disk radiance accumulated
// before capture is not discarded. This is a bounded approximation: it does
// not reconstruct the post-turn captured geodesic or any far-side crossings.
float gargIncomingLegLength(vec3 observerPosition, vec3 rayDirection)
{
    return max(-dot(observerPosition, rayDirection), 0.0);
}

// Invert the Schwarzschild turning-point relation for the outer root r >= 3M.
// With bCritical = 3*sqrt(3)*M, the cubic has the closed-form solution below.
float gargSchwarzschildTurningRadius(float impact, float bCritical)
{
    float b = max(impact, bCritical);
    float angle = acos(clamp(-bCritical / b, -1.0, 1.0)) / 3.0;
    return (2.0 * b / sqrt(3.0)) * cos(angle);
}

// Return code: 0 = not a lensing ray, 1 = valid broken ray, 2 = captured.
// Intersect a finite ray segment p + t*d, 0 <= t <= tMax, with the inside
// of a vertical cylinder. d need not be normalized.
bool gargCylinderInterval(
    vec2 p,
    vec2 d,
    float radius,
    float tMax,
    out vec2 interval)
{
    float a = dot(d, d);
    float radius2 = radius * radius;
    if (a < 1.0e-8)
    {
        if (dot(p, p) <= radius2)
        {
            interval = vec2(0.0, tMax);
            return tMax > 0.0;
        }
        interval = vec2(0.0);
        return false;
    }

    float halfB = dot(p, d);
    float c = dot(p, p) - radius2;
    float discriminant = halfB * halfB - a * c;
    if (discriminant < 0.0)
    {
        interval = vec2(0.0);
        return false;
    }

    float root = sqrt(max(discriminant, 0.0));
    float t0 = (-halfB - root) / a;
    float t1 = (-halfB + root) / a;
    interval = vec2(max(t0, 0.0), min(t1, tMax));
    return interval.y > interval.x;
}

// A straight segment can cross the annulus in zero, one or two intervals.
// Returned intervals are ordered by increasing ray distance.
int gargAnnulusIntervals(
    vec2 p,
    vec2 d,
    float tMax,
    float innerRadius,
    float outerRadius,
    out vec2 interval0,
    out vec2 interval1)
{
    interval0 = vec2(0.0);
    interval1 = vec2(0.0);

    vec2 outer;
    if (!gargCylinderInterval(p, d, outerRadius, tMax, outer))
        return 0;

    vec2 inner;
    bool hitsInner = gargCylinderInterval(p, d, innerRadius, tMax, inner);
    if (!hitsInner || inner.y <= outer.x || inner.x >= outer.y)
    {
        interval0 = outer;
        return 1;
    }

    int count = 0;
    float leftEnd = min(outer.y, inner.x);
    if (leftEnd > outer.x)
    {
        interval0 = vec2(outer.x, leftEnd);
        count = 1;
    }

    float rightStart = max(outer.x, inner.y);
    if (outer.y > rightStart)
    {
        if (count == 0)
            interval0 = vec2(rightStart, outer.y);
        else
            interval1 = vec2(rightStart, outer.y);
        count += 1;
    }
    return count;
}

// Exact line integral of a locally constant radial density multiplied by
// exp(-1.4*y^2/H^2), over a straight segment of length ds.
// y(s) = y0 + directionY*s. The caller should evaluate radial density and H
// at the segment midpoint; split only at analytic annulus boundaries, not by
// a runtime raymarch loop.
float gargGaussianColumnDensity(
    float y0,
    float directionY,
    float segmentLength,
    float scaleHeight,
    float radialDensity)
{
    float H = max(scaleHeight, 1.0e-5);
    float ds = max(segmentLength, 0.0);
    if (ds <= 0.0 || radialDensity <= 0.0)
        return 0.0;

    float y1 = y0 + directionY * ds;
    float dy = abs(directionY);
    float yMid = 0.5 * (y0 + y1);

    // Stable limiting form for almost horizontal or extremely short segments.
    if (dy * ds < H * 1.0e-3)
        return radialDensity * exp(-1.4 * yMid * yMid / (H * H)) * ds;

    // exp(-1.4*y^2/H^2) == exp(-y^2/(2*sigma^2)), sigma=H/sqrt(2.8).
    float sigma = H * inversesqrt(2.8);
    float invSqrtTwoSigma = 1.0 / (GARG_SQRT_TWO * sigma);
    float erfDelta = abs(
        gargErf(y1 * invSqrtTwoSigma)
      - gargErf(y0 * invSqrtTwoSigma)
    );
    float integral = sigma * GARG_SQRT_PI_OVER_TWO * erfDelta / dy;
    return radialDensity * max(integral, 0.0);
}

// Homogeneous-segment radiative transfer. sourceRadiance is the source function
// (emission/extinction), not raw emissivity. This avoids step-size-dependent
// opacity and is stable when the disk is thinner than a pixel or ray step.
float gargOpticalOpacity(float columnDensity, float extinction)
{
    float tau = max(columnDensity, 0.0) * max(extinction, 0.0);
    return 1.0 - exp(-tau);
}

vec3 gargIntegratedDiskRadiance(vec3 sourceRadiance, float opacity)
{
    return sourceRadiance * clamp(opacity, 0.0, 1.0);
}

// Apply the legacy base-disk directional correction to the offline-calibrated
// source function. The caller evaluates diskTint(r, 0) and diskTint(r, toward)
// using the scene material parameters, then passes both values here.
// Returns false for invalid inputs or an unsafe tint denominator.
bool gargApplyDirectionalDiskSource(
    vec3 calibratedSource,
    vec3 tintAtZero,
    vec3 tintTowardObserver,
    float toward,
    out vec3 directionalSource)
{
    directionalSource = vec3(0.0);
    if (any(isnan(calibratedSource)) || any(isinf(calibratedSource))
        || isnan(toward) || isinf(toward)
        || toward < -1.0 || toward > 1.0)
        return false;

    // Avoid a needless multiply/divide and preserve exact LUT values at zero.
    if (toward == 0.0)
    {
        directionalSource = calibratedSource;
        return true;
    }

    if (any(isnan(tintAtZero)) || any(isinf(tintAtZero))
        || any(isnan(tintTowardObserver)) || any(isinf(tintTowardObserver))
        || any(lessThanEqual(tintAtZero, vec3(1.0e-8)))
        || any(lessThanEqual(tintTowardObserver, vec3(1.0e-8))))
        return false;

    float beam = pow(clamp(1.0 + 0.6 * toward, 0.25, 2.2), 3.0);
    directionalSource = calibratedSource * beam
        * (tintTowardObserver / tintAtZero);
    if (any(isnan(directionalSource)) || any(isinf(directionalSource)))
    {
        directionalSource = vec3(0.0);
        return false;
    }
    return true;
}

// Accumulate one ordered homogeneous segment using Beer-Lambert transfer.
// Reuse the same inout transmittance for every node, annulus interval and
// both straight legs of a broken ray; never reset it at a leg boundary.
vec3 gargAccumulateDiskSegment(
    vec3 accumulatedRadiance,
    inout float transmittance,
    vec3 sourceFunction,
    float segmentOpticalDepth)
{
    float segmentTransmittance = exp(-max(segmentOpticalDepth, 0.0));
    float segmentOpacity = 1.0 - segmentTransmittance;
    accumulatedRadiance += transmittance * sourceFunction * segmentOpacity;
    transmittance *= segmentTransmittance;
    return accumulatedRadiance;
}
