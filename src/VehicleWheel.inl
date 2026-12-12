// X is the axle. Both faces are finished so the same wheel can sit in a bike fork.
inline void Builder::wheel(V center, float radius, float width, V rimTint) {
    constexpr float turn = 6.28318530718f;
    const V axle(1, 0, 0);
    const V belt(.024f, .029f, .036f), tread(.054f, .062f, .071f);
    const V graphite(.085f, .105f, .133f), recess(.017f, .022f, .030f);
    const V steel(.33f, .38f, .43f), bright(.64f, .69f, .72f);
    const int segments = detail ? 24 : 10;
    auto radial = [](float angle) { return V(0, std::cos(angle), std::sin(angle)); };
    V directions[24];
    for (int i = 0; i < segments; ++i)
        directions[i] = radial(turn * i / segments);

    // Revolve a section of the profile, measured in fractions of full width and radius.
    // Share normals along the circumference and keep sharp edges between sections.
    auto strip = [&](float side, float x0, float r0, float x1, float r1, V tint, int mat) {
        const V start = center + axle * (side * width * x0);
        const V end = center + axle * (side * width * x1);
        const V axialNormal = axle * (side * radius * (r0 - r1));
        const float radialNormal = width * (x1 - x0);
        for (int i = 0; i < segments; ++i) {
            const int j = (i + 1) % segments;
            const V u = directions[side > 0 ? i : j], v = directions[side > 0 ? j : i];
            const V n = glm::normalize(axialNormal + u * radialNormal);
            const V m = glm::normalize(axialNormal + v * radialNormal);
            const V a = start + u * (r0 * radius), b = start + v * (r0 * radius);
            const V c = end + v * (r1 * radius), d = end + u * (r1 * radius);
            vertex(a, n, tint, mat);
            vertex(b, m, tint, mat);
            vertex(c, m, tint, mat);
            if (r1 > 0) {
                vertex(c, m, tint, mat);
                vertex(d, n, tint, mat);
                vertex(a, n, tint, mat);
            }
        }
    };
    if (!detail) {
        strip(1, -.48f, 1, .48f, 1, tread, Rubber);
        for (float side : {-1.f, 1.f}) {
            strip(side, .48f, 1, .48f, .60f, belt, Rubber);
            strip(side, .48f, .60f, .42f, .48f, rimTint, Paint);
            strip(side, .42f, .48f, .42f, 0, graphite, Metal);
        }
        return;
    }

    auto rib = [&](V a, V b, float halfDepth, float halfThickness, V tint, int mat) {
        const V direction = glm::normalize(b - a);
        box((a + b) * .5f, V(halfDepth, .5f * glm::length(b - a), halfThickness),
            tint, mat, 0.f, glm::mat3(axle, direction, glm::cross(axle, direction)));
    };
    strip(1, -.395f, .949f, .395f, .949f, belt, Rubber);
    strip(1, .405f, .801f, -.405f, .801f, belt, Rubber);
    strip(1, -.386f, .604f, .386f, .604f, graphite, Metal);
    for (float side : {-1.f, 1.f}) {
        strip(side, .395f, .949f, .479f, .910f, tread, Rubber);
        strip(side, .479f, .910f, .479f, .842f, belt, Rubber);
        strip(side, .479f, .842f, .405f, .801f, tread, Rubber);

        // Turned lip, inset barrel and stepped drive cap.
        strip(side, .386f, .604f, .468f, .575f, steel, Metal);
        strip(side, .468f, .575f, .468f, .532f, rimTint, Paint);
        strip(side, .468f, .532f, .435f, .504f, bright, Metal);
        strip(side, .435f, .504f, .302f, .461f, graphite, Metal);
        strip(side, .302f, .461f, .293f, .232f, recess, Metal);
        strip(side, .293f, .232f, .424f, .216f, graphite, Metal);
        strip(side, .424f, .216f, .460f, .174f, steel, Metal);
        strip(side, .460f, .174f, .460f, .118f, graphite, Metal);
        strip(side, .460f, .118f, .497f, .107f, bright, Metal);
        strip(side, .497f, .107f, .497f, 0, rimTint, Paint);
        const V face = axle * (side * width);
        for (int i = 0; i < 6; ++i) {
            const float angle = turn * i / 6;
            const V origin = center + face * .36f;
            rib(origin + radial(angle) * (.206f * radius),
                origin + radial(angle + .22f) * (.535f * radius),
                .059f * width, .040f * radius, steel, Metal);
            const V bolt = center + radial(angle) * (.146f * radius);
            tube(bolt + face * .448f, bolt + face * .493f, .023f * radius, bright, Metal, 6);
        }
    }

    // Open triangular cells span the wheel between the barrel and the contact belt.
    for (int i = 0; i < 18; ++i) {
        const float angle = turn * i / 18;
        const V root = center + radial(angle) * (.591f * radius);
        for (float side : {-1.f, 1.f})
            rib(root, center + radial(angle + side * turn / 36) * (.819f * radius),
                .38f * width, .014f * radius, graphite, Rubber);
    }

    // Split chevrons follow the tyre curvature. Lug tips stay on the contact radius.
    for (int i = 0; i < segments; ++i) {
        const float angle = turn * i / segments;
        auto point = [&](float x, float offset, float r) {
            const float sweep = std::abs(x) > .1f ? .11f : 0.f;
            return center + axle * (x * width) + radial(angle + offset - sweep) * (radius * r);
        };
        for (float side : {-1.f, 1.f}) {
            const float x0 = side > 0 ? .008f : -.482f;
            const float x1 = side > 0 ? .482f : .008f;
            const V a = point(x0, 0, 1), b = point(x0, .153f, 1);
            const V c = point(x1, .153f, 1), d = point(x1, 0, 1);
            const V e = point(x0, 0, .902f), f = point(x0, .153f, .902f);
            const V g = point(x1, .153f, .902f), h = point(x1, 0, .902f);
            quad(a, b, c, d, tread, Rubber);
            quad(h, g, f, e, belt, Rubber);
            quad(a, d, h, e, belt, Rubber);
            quad(b, f, g, c, belt, Rubber);
            quad(a, e, f, b, tread, Rubber);
            quad(d, c, g, h, tread, Rubber);
        }
    }
}
