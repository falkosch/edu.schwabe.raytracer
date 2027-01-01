#include "scenemodel_tests.h"

namespace scenemodel::test
{
    namespace
    {
        Float value(const ChannelModel& channel)
        {
            Assert::IsTrue(channel.kind == ChannelKind::Constant, L"a constant", LINE_INFO());
            return channel.color.values[0];
        }
    }

    TEST_CLASS (MaterialModelTest)
    {
        public
        :
        TEST_METHOD(typesSetTheirChannels)
        {
            MaterialModel material;
            material.color = Color::grey(Half<Float>());
            material.specular = static_cast<Float>(0.04);
            material.roughness = static_cast<Float>(0.3);

            material.type = MaterialType::Matte;
            Assert::AreEqual(
                Half<Float>(), value(material.effectiveChannel(MaterialChannel::Diffusion)), L"matte diffusion",
                LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Reflectance)), L"matte lobe off",
                LINE_INFO()
            );
            Assert::AreEqual(
                One<Float>(), value(material.effectiveChannel(MaterialChannel::Roughness)), L"matte roughness",
                LINE_INFO()
            );

            material.type = MaterialType::Plastic;
            Assert::AreEqual(
                static_cast<Float>(0.04), value(material.effectiveChannel(MaterialChannel::Specular)), L"plastic F0",
                LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.3), value(material.effectiveChannel(MaterialChannel::Roughness)),
                L"plastic roughness", LINE_INFO()
            );

            material.type = MaterialType::Metal;
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Diffusion)), L"no diffusion",
                LINE_INFO()
            );
            Assert::AreEqual(
                Half<Float>(), value(material.effectiveChannel(MaterialChannel::Specular)), L"metal F0", LINE_INFO()
            );

            material.type = MaterialType::Dielectric;
            material.ior = OneHalf<Float>();
            // down to 1/e after the distance: its absorption length
            material.absorptionColor = Color::grey(std::exp(-One<Float>()));
            material.absorptionDistance = static_cast<Float>(3);
            Assert::AreEqual(
                static_cast<Float>(0.04), value(material.effectiveChannel(MaterialChannel::Specular)),
                static_cast<Float>(1e-6), L"F0 of glass", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(3), material.effectiveChannel(MaterialChannel::Transmittance).color.values[2],
                static_cast<Float>(1e-4), L"absorption lengths", LINE_INFO()
            );

            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Subsurface)), L"no scattering",
                LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Diffusion)), L"clear glass", LINE_INFO()
            );
            Assert::IsFalse(material.scatters(), L"clear glass doesn't scatter", LINE_INFO());
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Translucency)), L"not thin", LINE_INFO()
            );

            // milk glass: the colour's share diffuses, spread by the scattering lengths
            material.cloudiness = static_cast<Float>(0.25);
            material.scatteringDistance = static_cast<Float>(3);
            material.scatteringTint = Color::linearSRGB(static_cast<Float>(0.25), Half<Float>(), One<Float>());
            Assert::IsTrue(material.scatters(), L"milk glass scatters", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.125), value(material.effectiveChannel(MaterialChannel::Diffusion)),
                L"the colour times the cloudiness", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(3), material.effectiveChannel(MaterialChannel::Subsurface).color.values[2],
                L"milk glass's scattering lengths", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(3), material.effectiveChannel(MaterialChannel::Transmittance).color.values[2],
                static_cast<Float>(1e-4), L"still absorbing", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.04), value(material.effectiveChannel(MaterialChannel::Specular)),
                static_cast<Float>(1e-6), L"still glass", LINE_INFO()
            );
            material.color = Color{ColorSpace::SRGB, One<Float3>()};
            Assert::IsTrue(
                material.effectiveChannel(MaterialChannel::Diffusion).color.space == ColorSpace::LinearSRGB,
                L"scaled in linear sRGB", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.25), value(material.effectiveChannel(MaterialChannel::Diffusion)),
                static_cast<Float>(1e-6), L"white times the cloudiness", LINE_INFO()
            );
            // a measured spectrum stays one, times the cloudiness
            material.color = Color::ofSpectrum(std::make_shared<const SpectrumTable>(
                SpectrumTable{{}, static_cast<Float>(400), Zero<Float>(), {Half<Float>()}}
            ));
            const auto milky = material.effectiveChannel(MaterialChannel::Diffusion);
            Assert::IsTrue(
                milky.kind == ChannelKind::Product && milky.factors.size() == 2
                    && milky.factors[0].color == material.color,
                L"the spectrum times the cloudiness", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.25), milky.factors[1].color.values[1], L"the cloudiness", LINE_INFO()
            );
            material.color = Color::grey(Half<Float>());
            material.cloudiness = Zero<Float>();

            material.type = MaterialType::Subsurface;
            Assert::AreEqual(
                Half<Float>(), value(material.effectiveChannel(MaterialChannel::Diffusion)), L"subsurface albedo",
                LINE_INFO()
            );
            Assert::AreEqual(
                One<Float>(), value(material.effectiveChannel(MaterialChannel::Reflectance)), L"its clear coat",
                LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.04), value(material.effectiveChannel(MaterialChannel::Specular)),
                L"subsurface F0", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.3), value(material.effectiveChannel(MaterialChannel::Roughness)),
                L"subsurface roughness", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(3), material.effectiveChannel(MaterialChannel::Subsurface).color.values[2],
                L"scattering lengths", LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Transmittance)), L"opaque",
                LINE_INFO()
            );

            material.type = MaterialType::Emissive;
            Assert::AreEqual(Half<Float>(), value(material.effectiveChannel(MaterialChannel::Emittance)), L"emittance",
                             LINE_INFO());
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Diffusion)), L"no diffusion",
                LINE_INFO()
            );

            material.type = MaterialType::Translucent;
            material.translucency = static_cast<Float>(0.75);
            Assert::AreEqual(
                Half<Float>(), value(material.effectiveChannel(MaterialChannel::Diffusion)), L"translucent diffusion",
                LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.75), value(material.effectiveChannel(MaterialChannel::Translucency)),
                L"its translucency", LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Reflectance)), L"translucent lobe off",
                LINE_INFO()
            );
            Assert::AreEqual(
                One<Float>(), value(material.effectiveChannel(MaterialChannel::Roughness)), L"translucent roughness",
                LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Subsurface)), L"thin: no scattering",
                LINE_INFO()
            );

            // a gloss on it: plastic's lobe of the sheen and the roughness
            material.sheen = static_cast<Float>(0.04);
            material.roughness = static_cast<Float>(0.4);
            Assert::IsTrue(material.glossy(), L"glossy", LINE_INFO());
            Assert::AreEqual(
                One<Float>(), value(material.effectiveChannel(MaterialChannel::Reflectance)), L"the gloss's lobe",
                LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.04), value(material.effectiveChannel(MaterialChannel::Specular)), L"its F0",
                LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.4), value(material.effectiveChannel(MaterialChannel::Roughness)),
                L"its roughness", LINE_INFO()
            );
            Assert::AreEqual(static_cast<Float>(0.04), material.heatProperties().specular, L"for heat too", LINE_INFO());

            // a colour for either side: their sum sent on, the transmitted one's share of it to the far side
            material.color = Color::linearSRGB(static_cast<Float>(0.1), static_cast<Float>(0.2), Zero<Float>());
            material.transmitted = Color::linearSRGB(static_cast<Float>(0.3), static_cast<Float>(0.2), Zero<Float>());
            Assert::IsTrue(material.twoSided(), L"two-sided", LINE_INFO());
            const auto sum = material.effectiveChannel(MaterialChannel::Diffusion).color.values;
            const auto share = material.effectiveChannel(MaterialChannel::Translucency).color.values;
            Assert::AreEqual(static_cast<Float>(0.4), x(sum), static_cast<Float>(1e-6), L"red sum", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), y(sum), static_cast<Float>(1e-6), L"green sum", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), z(sum), L"no blue", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.75), x(share), static_cast<Float>(1e-6), L"red share", LINE_INFO());
            Assert::AreEqual(Half<Float>(), y(share), static_cast<Float>(1e-6), L"green share", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), z(share), L"none of nothing", LINE_INFO());
            material.type = MaterialType::Matte;
            Assert::IsFalse(material.twoSided() || material.glossy(), L"a translucent one's alone", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.1), value(material.effectiveChannel(MaterialChannel::Diffusion)),
                L"matte: the colour", LINE_INFO()
            );
            Assert::IsFalse(material.scatters(), L"thin", LINE_INFO());
        }

        // White light has the absorption colour after the absorption distance: per channel the length distance / -ln
        TEST_METHOD(absorptionLengthsBringWhiteToTheColourAfterTheDistance)
        {
            MaterialModel material;
            material.type = MaterialType::Dielectric;
            Assert::IsFalse(material.absorbs(), L"clear by default", LINE_INFO());
            Assert::AreEqual(One<Float>(), material.absorptionDistance, L"the default distance", LINE_INFO());
            Assert::IsTrue(material.absorptionLengths()[1] > static_cast<Float>(1e5), L"white: practically clear",
                           LINE_INFO());

            material.absorptionColor = Color::linearSRGB(Half<Float>(), static_cast<Float>(0.25), One<Float>());
            material.absorptionDistance = Two<Float>();
            Assert::IsTrue(material.absorbs(), L"a colour absorbs", LINE_INFO());
            const auto lengths = material.absorptionLengths();
            Assert::AreEqual(static_cast<Float>(2.0 / std::log(2.0)), lengths[0], static_cast<Float>(1e-4), L"half",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.0 / std::log(2.0)), lengths[1], static_cast<Float>(1e-4),
                             L"a quarter", LINE_INFO());
            Assert::IsTrue(lengths[2] > static_cast<Float>(2e5), L"the white channel", LINE_INFO());
            for (auto channel = 0; channel < 2; ++channel)
            {
                Assert::AreEqual(
                    static_cast<double>(toLinearSRGB(material.absorptionColor)[channel]),
                    std::exp(-2.0 / static_cast<double>(lengths[channel])), 1e-5, L"the colour after the distance",
                    LINE_INFO()
                );
            }

            // black is nearly opaque, not a length of 0
            material.absorptionColor = Color::grey(Zero<Float>());
            Assert::AreEqual(
                static_cast<Float>(2.0 / -std::log(1e-6)), material.absorptionLengths()[0], static_cast<Float>(1e-4),
                L"black", LINE_INFO()
            );
            // picked in another space
            material.absorptionColor = Color{ColorSpace::SRGB, One<Float3>()};
            Assert::IsFalse(material.absorbs(), L"sRGB white is clear", LINE_INFO());
            // the type's channel has them
            material.absorptionColor = Color::grey(Half<Float>());
            Assert::AreEqual(
                material.absorptionLengths()[0],
                material.typeChannel(MaterialChannel::Transmittance).color.values[0], L"the channel", LINE_INFO()
            );
        }

        TEST_METHOD(scatteringLengthsAreTheDistanceTimesTheTint)
        {
            MaterialModel material;
            material.type = MaterialType::Subsurface;
            Assert::AreEqual(static_cast<Float>(0.1), material.scatteringLengths()[2], L"the default", LINE_INFO());
            material.scatteringDistance = static_cast<Float>(0.4);
            material.scatteringTint = Color::linearSRGB(One<Float>(), Half<Float>(), static_cast<Float>(0.25));
            const auto lengths = material.scatteringLengths();
            Assert::AreEqual(static_cast<Float>(0.4), lengths[0], L"red", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.2), lengths[1], static_cast<Float>(1e-6), L"green", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), lengths[2], static_cast<Float>(1e-6), L"blue", LINE_INFO());
            Assert::AreEqual(
                lengths[1], material.typeChannel(MaterialChannel::Subsurface).color.values[1], L"the channel",
                LINE_INFO()
            );

            // no distance or a black tint: nothing scatters, and the type still has its channel
            material.scatteringDistance = Zero<Float>();
            Assert::AreEqual(Zero<Float>(), material.scatteringLengths()[0], L"no distance", LINE_INFO());
            Assert::IsTrue(material.scatters(), L"the type", LINE_INFO());
            material.scatteringDistance = static_cast<Float>(0.4);
            material.scatteringTint = Color::grey(Zero<Float>());
            Assert::AreEqual(Zero<Float>(), material.scatteringLengths()[1], L"a black tint", LINE_INFO());
        }

        TEST_METHOD(defaultsAreMatteWithoutTheNewParametersEffects)
        {
            const MaterialModel material;
            Assert::IsTrue(material.type == MaterialType::Matte, L"matte", LINE_INFO());
            Assert::AreEqual(Half<Float>(), material.translucency, L"translucency", LINE_INFO());
            Assert::IsTrue(material.subsurfaceMethod == ScatteringMethod::Profile, L"profile", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), material.anisotropy, L"anisotropy", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), material.cloudiness, L"cloudiness", LINE_INFO());
            Assert::IsFalse(material.scatters(), L"doesn't scatter", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), material.metalness, L"metalness", LINE_INFO());
            Assert::IsFalse(material.partlyMetal(), L"no metal", LINE_INFO());
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Translucency)), L"no translucency",
                LINE_INFO()
            );
            Assert::AreEqual(ASizeT{11}, MaterialChannelCount, L"the channels", LINE_INFO());
        }

        static MaterialModel given()
        {
            MaterialModel material;
            material.type = MaterialType::Dielectric;
            material.color =
                Color::linearSRGB(static_cast<Float>(0.2), static_cast<Float>(0.4), static_cast<Float>(0.6));
            material.specular = static_cast<Float>(0.05);
            material.roughness = static_cast<Float>(0.3);
            material.ior = OneHalf<Float>();
            material.absorptionColor =
                Color::linearSRGB(static_cast<Float>(0.9), Half<Float>(), static_cast<Float>(0.2));
            material.absorptionDistance = Two<Float>();
            material.scatteringDistance = static_cast<Float>(0.3);
            material.scatteringTint =
                Color::linearSRGB(static_cast<Float>(0.3), static_cast<Float>(0.6), One<Float>());
            material.channelOverride(MaterialChannel::Roughness) = ChannelModel::image("checker");
            return material;
        }

        // Every member counts in ==, and every component of the absorption
        TEST_METHOD(equalsItsCopy)
        {
            const auto copy = given();
            Assert::IsTrue(copy == given(), L"equal", LINE_INFO());
            Assert::IsFalse(copy != given(), L"not unequal", LINE_INFO());
            Assert::IsTrue(MaterialModel{} == MaterialModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(differsByType)
        {
            {
                auto changed = given();
                changed.type = MaterialType::Metal;
                Assert::IsFalse(changed == given(), L"changed.type = MaterialType::Metal;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.type = MaterialType::Metal;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByColor)
        {
            {
                auto changed = given();
                changed.color = Color::grey(Half<Float>());
                Assert::IsFalse(changed == given(), L"changed.color = Color::grey(Half<Float>());", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.color = Color::grey(Half<Float>());", LINE_INFO());
            }
        }

        TEST_METHOD(differsBySpecular)
        {
            {
                auto changed = given();
                changed.specular += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.specular += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.specular += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByRoughness)
        {
            {
                auto changed = given();
                changed.roughness += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.roughness += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.roughness += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByIor)
        {
            {
                auto changed = given();
                changed.ior += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.ior += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.ior += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByAbsorption)
        {
            for (auto component = 0; component < 3; ++component)
            {
                auto changed = given();
                changed.absorptionColor.values[component] -= static_cast<Float>(0.1);
                Assert::IsFalse(changed == given(), L"changed.absorptionColor.values[component]", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.absorptionColor.values[component]", LINE_INFO());
            }
            {
                auto changed = given();
                changed.absorptionColor.space = ColorSpace::SRGB;
                Assert::IsFalse(changed == given(), L"changed.absorptionColor.space", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.absorptionColor.space", LINE_INFO());
            }
            {
                auto changed = given();
                changed.absorptionDistance += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.absorptionDistance += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.absorptionDistance += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByScattering)
        {
            for (auto component = 0; component < 3; ++component)
            {
                auto changed = given();
                changed.scatteringTint.values[component] -= static_cast<Float>(0.1);
                Assert::IsFalse(changed == given(), L"changed.scatteringTint.values[component]", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.scatteringTint.values[component]", LINE_INFO());
            }
            {
                auto changed = given();
                changed.scatteringTint.space = ColorSpace::SRGB;
                Assert::IsFalse(changed == given(), L"changed.scatteringTint.space", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.scatteringTint.space", LINE_INFO());
            }
            {
                auto changed = given();
                changed.scatteringDistance += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.scatteringDistance += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.scatteringDistance += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByTranslucency)
        {
            auto changed = given();
            changed.translucency += One<Float>();
            Assert::IsFalse(changed == given(), L"changed.translucency += One<Float>();", LINE_INFO());
            Assert::IsTrue(changed != given(), L"changed.translucency += One<Float>();", LINE_INFO());
        }

        TEST_METHOD(differsByTransmittedColour)
        {
            auto changed = given();
            changed.transmitted = Color::grey(Half<Float>());
            Assert::IsFalse(changed == given(), L"changed.transmitted", LINE_INFO());
            Assert::IsTrue(changed != given(), L"changed.transmitted", LINE_INFO());
        }

        TEST_METHOD(differsBySheen)
        {
            auto changed = given();
            changed.sheen += One<Float>();
            Assert::IsFalse(changed == given(), L"changed.sheen += One<Float>();", LINE_INFO());
            Assert::IsTrue(changed != given(), L"changed.sheen += One<Float>();", LINE_INFO());
        }

        TEST_METHOD(differsByFilm)
        {
            {
                auto changed = given();
                changed.filmThickness += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.filmThickness += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.filmThickness += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.filmIor += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.filmIor += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.filmIor += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByMetalness)
        {
            auto changed = given();
            changed.metalness += Half<Float>();
            Assert::IsFalse(changed == given(), L"another metalness", LINE_INFO());
            Assert::IsTrue(changed != given(), L"another metalness", LINE_INFO());
        }

        TEST_METHOD(differsByBumpHeight)
        {
            auto changed = given();
            changed.bumpHeight = static_cast<Float>(-0.1);
            Assert::IsTrue(changed != given(), L"changed.bumpHeight = -0.1;", LINE_INFO());
        }

        TEST_METHOD(differsByTheColourBeyondTheVisible)
        {
            auto changed = given();
            changed.beyondVisible.nearInfrared = Half<Float>();
            Assert::IsTrue(changed != given(), L"another near infrared", LINE_INFO());
            changed = given();
            changed.beyondVisible.ultraviolet = Half<Float>();
            Assert::IsTrue(changed != given(), L"another ultraviolet", LINE_INFO());
            const auto table =
                SpectrumTable{{}, static_cast<Float>(400), static_cast<Float>(400), {Zero<Float>(), One<Float>()}};
            changed = given();
            changed.beyondVisible.spectrum = std::make_shared<const SpectrumTable>(table);
            Assert::IsTrue(changed != given(), L"a spectrum", LINE_INFO());
            auto same = given();
            same.beyondVisible.spectrum = std::make_shared<const SpectrumTable>(table);
            Assert::IsTrue(changed == same, L"compared by content", LINE_INFO());
        }

        TEST_METHOD(differsByItsHeat)
        {
            auto changed = given();
            changed.heat.emissivity = Half<Float>();
            Assert::IsTrue(changed != given(), L"another emissivity", LINE_INFO());
            changed = given();
            changed.heat.refractionIndex = static_cast<Float>(4);
            Assert::IsTrue(changed != given(), L"heat passes", LINE_INFO());
            changed = given();
            changed.heat.substance = Substance::Stone;
            Assert::IsTrue(changed != given(), L"another substance", LINE_INFO());
            changed = given();
            changed.heat.thickness = Two<Float>();
            Assert::IsTrue(changed != given(), L"a sheet", LINE_INFO());
        }

        // What it is made of: its type's, or its measured metal's, unless it says so
        TEST_METHOD(theTypeTellsTheSubstance)
        {
            MaterialModel material;
            for (const auto& [type, substance] : {std::pair{MaterialType::Matte, Substance::Plaster},
                                                  std::pair{MaterialType::Plastic, Substance::Plastic},
                                                  std::pair{MaterialType::Emissive, Substance::Plastic},
                                                  std::pair{MaterialType::Metal, Substance::Steel},
                                                  std::pair{MaterialType::Dielectric, Substance::Glass},
                                                  std::pair{MaterialType::Subsurface, Substance::Skin},
                                                  std::pair{MaterialType::Translucent, Substance::Paper}})
            {
                material.type = type;
                Assert::IsTrue(material.substance() == substance, L"by its type", LINE_INFO());
            }
            material.type = MaterialType::Metal;
            material.metal = raytracer::spectral::Metal::Cu;
            Assert::IsTrue(material.substance() == Substance::Copper, L"the measured metal", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.03), material.heatProperties().emissivity, L"copper's", LINE_INFO());
            material.heat.substance = Substance::Stone;
            Assert::IsTrue(material.substance() == Substance::Stone, L"given", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.94), material.heatProperties().emissivity, L"stone's", LINE_INFO());
        }

        TEST_METHOD(theSubstanceTellsHowHeatSpreads)
        {
            MaterialModel material;
            material.heat.substance = Substance::Steel;
            const auto steel = material.heatProperties().conduction;
            Assert::AreEqual(static_cast<Float>(50), steel.conductivity, L"W / (m K)", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(3.51e6), steel.capacity, static_cast<Float>(1e4), L"J / (m^3 K)",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.002), steel.thickness, static_cast<Float>(1e-6), L"2 mm",
                             LINE_INFO());
            material.heat.thickness = static_cast<Float>(10);
            Assert::AreEqual(static_cast<Float>(0.01), material.heatProperties().conduction.thickness,
                             static_cast<Float>(1e-6), L"given", LINE_INFO());
            material.heat.thickness = Zero<Float>();
            Assert::IsTrue(std::isinf(material.heatProperties().conduction.thickness), L"solid", LINE_INFO());
            material.heat = {};
            Assert::IsTrue(std::isinf(material.heatProperties().conduction.thickness), L"plaster is", LINE_INFO());
        }

        // What a thermal camera sees of a material that says nothing of it: its type's
        TEST_METHOD(theTypeTellsHowAMaterialEmitsHeat)
        {
            const auto of = [](const MaterialType type)
            {
                MaterialModel material;
                material.type = type;
                return material;
            };
            const auto wood = of(MaterialType::Matte).heatProperties();
            Assert::AreEqual(static_cast<Float>(0.95), wood.emissivity, L"matte", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), wood.specular, L"its rest diffuse", LINE_INFO());
            const auto metal = of(MaterialType::Metal).heatProperties();
            Assert::AreEqual(static_cast<Float>(0.05), metal.emissivity, L"metal", LINE_INFO());
            Assert::AreEqual(One<Float>(), metal.specular, L"a mirror", LINE_INFO());
            Assert::IsTrue(metal.metal, L"more to the sides", LINE_INFO());
            Assert::IsFalse(wood.metal || of(MaterialType::Dielectric).heatProperties().metal, L"less", LINE_INFO());
            auto glass = of(MaterialType::Dielectric);
            Assert::AreEqual(static_cast<Float>(0.9), glass.heatProperties().emissivity, L"glass", LINE_INFO());
            Assert::IsFalse(glass.heatProperties().refractionIndex.has_value(), L"opaque to heat", LINE_INFO());
            glass.glass = raytracer::spectral::Glass::Water;
            Assert::AreEqual(static_cast<Float>(0.987), glass.heatProperties().emissivity, L"water", LINE_INFO());
            glass.glass = raytracer::spectral::Glass::Diamond;
            Assert::IsTrue(glass.heatProperties().refractionIndex.has_value(), L"heat passes diamond", LINE_INFO());

            // what the material says counts more
            glass.heat.emissivity = Half<Float>();
            Assert::AreEqual(Half<Float>(), glass.heatProperties().emissivity, L"given", LINE_INFO());
            Assert::IsFalse(glass.heatProperties().refractionIndex.has_value(), L"so it is opaque", LINE_INFO());
            auto germanium = of(MaterialType::Metal);
            germanium.heat.refractionIndex = static_cast<Float>(4);
            Assert::IsTrue(germanium.heatProperties().refractionIndex == static_cast<Float>(4), L"a window",
                           LINE_INFO());
        }

        // The channel that goes on by it, by the type
        TEST_METHOD(theColourBeyondTheVisibleIsTheTypesColour)
        {
            auto material = MaterialModel{};
            Assert::IsFalse(material.beyondVisibleChannel().has_value(), L"nothing told", LINE_INFO());
            material.beyondVisible.nearInfrared = Half<Float>();
            Assert::IsTrue(material.beyondVisibleChannel() == MaterialChannel::Diffusion, L"matte", LINE_INFO());
            material.type = MaterialType::Metal;
            Assert::IsTrue(material.beyondVisibleChannel() == MaterialChannel::Specular, L"metal", LINE_INFO());
            material.type = MaterialType::Dielectric;
            Assert::IsTrue(material.beyondVisibleChannel() == MaterialChannel::Transmittance, L"glass", LINE_INFO());
            material.channelOverride(MaterialChannel::Transmittance) = ChannelModel::constant(Color{});
            Assert::IsFalse(material.beyondVisibleChannel().has_value(), L"lengths of its own", LINE_INFO());
            material.type = MaterialType::Emissive;
            Assert::IsFalse(material.beyondVisibleChannel().has_value(), L"glowing", LINE_INFO());
        }

        // The levels as a table, each held on its side; a spectrum counts on the sides it reaches
        TEST_METHOD(theLevelsBeyondTheVisibleAreHeldOnTheirSides)
        {
            auto beyond = BeyondVisibleModel{static_cast<Float>(0.7), static_cast<Float>(0.1), nullptr};
            const auto table = beyond.table();
            const auto at = [](const SpectrumTable& values, const double wavelength)
            {
                return x1(values.at(Float8(static_cast<Float>(wavelength))));
            };
            constexpr auto Tolerance = static_cast<Float>(1e-6);
            Assert::AreEqual(static_cast<Float>(0.7), at(table, 680.0), Tolerance, L"from the red edge", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.7), at(table, 1000.0), Tolerance, L"near infrared", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), at(table, 420.0), Tolerance, L"to the violet", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.1), at(table, 320.0), Tolerance, L"ultraviolet", LINE_INFO());
            beyond.ultraviolet.reset();
            Assert::IsTrue(beyond.tellsNearInfrared() && !beyond.tellsUltraviolet(), L"one side", LINE_INFO());
            const auto spectrumFrom = [](const double first, const double step)
            {
                return BeyondVisibleModel{{}, {}, std::make_shared<const SpectrumTable>(SpectrumTable{
                    {}, static_cast<Float>(first), static_cast<Float>(step), {Zero<Float>(), One<Float>()}
                })};
            };
            Assert::IsFalse(spectrumFrom(400.0, 300.0).tellsNearInfrared(), L"ends at 700 nm", LINE_INFO());
            Assert::IsTrue(spectrumFrom(400.0, 600.0).tellsNearInfrared(), L"ends at 1000 nm", LINE_INFO());
            Assert::IsFalse(spectrumFrom(400.0, 600.0).tellsUltraviolet(), L"begins at 400 nm", LINE_INFO());
            Assert::IsTrue(spectrumFrom(350.0, 600.0).tellsUltraviolet(), L"begins at 350 nm", LINE_INFO());
        }

        TEST_METHOD(onlyAPlasticIsPartlyMetal)
        {
            MaterialModel material;
            material.type = MaterialType::Plastic;
            Assert::IsFalse(material.partlyMetal(), L"plastic alone", LINE_INFO());
            material.metalness = static_cast<Float>(0.3);
            Assert::IsTrue(material.partlyMetal(), L"with a metalness", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.3), value(material.effectiveChannel(MaterialChannel::Metalness)), L"its channel",
                LINE_INFO()
            );
            for (const auto type : {MaterialType::Matte, MaterialType::Metal, MaterialType::Dielectric})
            {
                material.type = type;
                Assert::IsFalse(material.partlyMetal(), L"another type isn't", LINE_INFO());
                Assert::AreEqual(
                    Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Metalness)), L"none", LINE_INFO()
                );
            }
            // an image, whatever the metalness
            material.type = MaterialType::Plastic;
            material.metalness = Zero<Float>();
            material.channelOverride(MaterialChannel::Metalness) = ChannelModel::image("orm");
            Assert::IsTrue(material.partlyMetal(), L"by its channel", LINE_INFO());
            material.type = MaterialType::Matte;
            Assert::IsFalse(material.partlyMetal(), L"not a matte one", LINE_INFO());
        }

        TEST_METHOD(aHeightMakesItBumpy)
        {
            // any type, by a solid noise unless the channel is overridden; not by one value everywhere
            for (const auto type : {MaterialType::Matte, MaterialType::Dielectric, MaterialType::Emissive})
            {
                MaterialModel material;
                material.type = type;
                Assert::IsFalse(material.bumpy(), L"none by default", LINE_INFO());
                material.bumpHeight = static_cast<Float>(-0.1);
                Assert::IsTrue(material.bumpy(), L"with a height", LINE_INFO());
                Assert::IsTrue(
                    material.effectiveChannel(MaterialChannel::Bump).kind == ChannelKind::SolidNoise, L"by a noise",
                    LINE_INFO()
                );
                material.channelOverride(MaterialChannel::Bump) = ChannelModel::image("marble");
                Assert::IsTrue(material.bumpy(), L"by an image", LINE_INFO());
                material.channelOverride(MaterialChannel::Bump) =
                    ChannelModel::constant(Color::grey(One<Float>()));
                Assert::IsFalse(material.bumpy(), L"flat", LINE_INFO());
                material.channelOverride(MaterialChannel::Bump) = ChannelModel::image("marble");
                material.bumpHeight = Zero<Float>();
                Assert::IsFalse(material.bumpy(), L"no height", LINE_INFO());
            }
        }

        TEST_METHOD(wavesNeedNoHeight)
        {
            MaterialModel material;
            Assert::IsFalse(material.wavy() || material.hasWaves(), L"none by default", LINE_INFO());
            material.channelOverride(MaterialChannel::Bump) = ChannelModel::wavesOf({});
            Assert::IsTrue(material.wavy() && material.bumpy(), L"without a bump height", LINE_INFO());
            Assert::IsTrue(material.hasWaves(), L"among its channels", LINE_INFO());
            // (a part of other bumps has their height)
            material.channelOverride(MaterialChannel::Bump) =
                ChannelModel::layered({ChannelModel::image("marble"), ChannelModel::wavesOf({})});
            Assert::IsFalse(material.wavy() || material.bumpy(), L"in a layer", LINE_INFO());
            Assert::IsTrue(material.hasWaves(), L"still among its channels", LINE_INFO());
            material.channelOverride(MaterialChannel::Bump) = ChannelModel::image("marble");
            Assert::IsFalse(material.hasWaves(), L"others", LINE_INFO());
        }

        TEST_METHOD(onlyADielectricHasAFilm)
        {
            MaterialModel material;
            Assert::IsFalse(material.filmed(), L"none by default", LINE_INFO());
            material.type = MaterialType::Dielectric;
            Assert::IsFalse(material.filmed(), L"nor on glass", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Film)), L"no channel",
                             LINE_INFO());
            material.filmThickness = static_cast<Float>(300);
            Assert::IsTrue(material.filmed(), L"with a thickness", LINE_INFO());
            Assert::AreEqual(One<Float>(), value(material.effectiveChannel(MaterialChannel::Film)), L"all of it",
                             LINE_INFO());
            material.type = MaterialType::Plastic;
            Assert::IsFalse(material.filmed(), L"not on plastic", LINE_INFO());
        }

        TEST_METHOD(differsBySubsurfaceMethod)
        {
            auto changed = given();
            changed.subsurfaceMethod = ScatteringMethod::RandomWalk;
            Assert::IsFalse(changed == given(), L"changed.subsurfaceMethod = ScatteringMethod::RandomWalk;",
                            LINE_INFO());
            Assert::IsTrue(changed != given(), L"changed.subsurfaceMethod = ScatteringMethod::RandomWalk;",
                           LINE_INFO());
        }

        TEST_METHOD(differsByAnisotropy)
        {
            auto changed = given();
            changed.anisotropy += Half<Float>();
            Assert::IsFalse(changed == given(), L"changed.anisotropy += Half<Float>();", LINE_INFO());
            Assert::IsTrue(changed != given(), L"changed.anisotropy += Half<Float>();", LINE_INFO());
        }

        TEST_METHOD(differsByCloudiness)
        {
            auto changed = given();
            changed.cloudiness += Half<Float>();
            Assert::IsFalse(changed == given(), L"changed.cloudiness += Half<Float>();", LINE_INFO());
            Assert::IsTrue(changed != given(), L"changed.cloudiness += Half<Float>();", LINE_INFO());
        }

        TEST_METHOD(differsByBrightness)
        {
            auto changed = given();
            changed.brightness += Half<Float>();
            Assert::IsFalse(changed == given(), L"changed.brightness += Half<Float>();", LINE_INFO());
            Assert::IsTrue(changed != given(), L"changed.brightness += Half<Float>();", LINE_INFO());
        }

        TEST_METHOD(differsByMetal)
        {
            auto changed = given();
            changed.metal = raytracer::spectral::Metal::Au;
            Assert::IsFalse(changed == given(), L"changed.metal = Au;", LINE_INFO());
            Assert::IsTrue(changed != given(), L"changed.metal = Au;", LINE_INFO());
        }

        TEST_METHOD(differsByGlass)
        {
            auto changed = given();
            changed.glass = raytracer::spectral::Glass::F2;
            Assert::IsFalse(changed == given(), L"changed.glass = F2;", LINE_INFO());
            Assert::IsTrue(changed != given(), L"changed.glass = F2;", LINE_INFO());
        }

        TEST_METHOD(differsByAbbeNumber)
        {
            auto changed = given();
            changed.abbeNumber += static_cast<Float>(30);
            Assert::IsFalse(changed == given(), L"changed.abbeNumber += 30;", LINE_INFO());
            Assert::IsTrue(changed != given(), L"changed.abbeNumber += 30;", LINE_INFO());
        }

        TEST_METHOD(dielectricsDisperseByTheirGlassOrAbbeNumber)
        {
            // a named glass's index replaces the ior; without a glass, an Abbe number disperses around the ior; only
            // dielectrics disperse
            MaterialModel material;
            material.type = MaterialType::Dielectric;
            material.ior = static_cast<Float>(1.7);
            Assert::IsFalse(material.dispersion().disperses(), L"none by default", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.7), material.effectiveIor(), L"the ior", LINE_INFO());
            material.abbeNumber = static_cast<Float>(40);
            Assert::IsTrue(material.dispersion().disperses(), L"by the Abbe number", LINE_INFO());
            material.glass = raytracer::spectral::Glass::SF11;
            Assert::AreEqual(
                raytracer::spectral::Dispersion::indexOf(raytracer::spectral::Glass::SF11), material.effectiveIor(),
                L"the glass's index", LINE_INFO()
            );
            const auto f0 = sqr((material.effectiveIor() - One<Float>()) / (material.effectiveIor() + One<Float>()));
            Assert::AreEqual(
                f0, x(toLinearSRGB(material.effectiveChannel(MaterialChannel::Specular).color)),
                static_cast<Float>(1e-6), L"F0 of the glass's index", LINE_INFO()
            );
            material.type = MaterialType::Plastic;
            Assert::IsFalse(material.dispersion().disperses(), L"plastic", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.7), material.effectiveIor(), L"plastic's own index", LINE_INFO());
        }

        TEST_METHOD(anAbbeNumberAtOrBelowTheLeastDoesNotDisperse)
        {
            // Cauchy's law would give an index of 0 or less within the visible range: the compiler gets none
            MaterialModel material;
            material.type = MaterialType::Dielectric;
            material.ior = OneHalf<Float>();
            const auto least = raytracer::spectral::Dispersion::leastAbbeNumber(material.ior);
            material.abbeNumber = least * static_cast<Float>(0.99);
            Assert::IsFalse(material.dispersion().disperses(), L"below", LINE_INFO());
            material.abbeNumber = least * static_cast<Float>(1.01);
            Assert::IsTrue(material.dispersion().disperses(), L"above", LINE_INFO());
        }

        TEST_METHOD(measuredMetalsTakeTheirF0AsTheSpecularChannel)
        {
            // a metal's own colour gives way to the measured metal's F0 spectrum, whose edge the channel takes as long
            // as it isn't overridden; other types don't take it
            MaterialModel material;
            material.type = MaterialType::Metal;
            material.metal = raytracer::spectral::Metal::Cu;
            const auto specular = material.effectiveChannel(MaterialChannel::Specular);
            Assert::IsTrue(specular.color.space == ColorSpace::Spectrum, L"a spectrum", LINE_INFO());
            Assert::IsTrue(
                specular.color.spectrum == metalReflectance(raytracer::spectral::Metal::Cu), L"F0", LINE_INFO()
            );
            Assert::IsTrue(material.measuredMetal() == raytracer::spectral::Metal::Cu, L"measured", LINE_INFO());
            material.channelOverride(MaterialChannel::Specular) = ChannelModel::constant(Color::grey(Half<Float>()));
            Assert::IsFalse(material.measuredMetal().has_value(), L"overridden", LINE_INFO());
            material.channelOverride(MaterialChannel::Specular).reset();
            material.type = MaterialType::Plastic;
            Assert::IsFalse(material.measuredMetal().has_value(), L"plastic", LINE_INFO());
            Assert::IsTrue(
                material.effectiveChannel(MaterialChannel::Specular).color.space != ColorSpace::Spectrum,
                L"plastic's own F0", LINE_INFO()
            );
        }

        TEST_METHOD(differsByChannels)
        {
            {
                auto changed = given();
                changed.channelOverride(MaterialChannel::Roughness).reset();
                Assert::IsFalse(changed == given(), L"override removed", LINE_INFO());
                Assert::IsTrue(changed != given(), L"override removed", LINE_INFO());
            }
            {
                auto changed = given();
                changed.channelOverride(MaterialChannel::Roughness) = ChannelModel::image("marble");
                Assert::IsFalse(changed == given(), L"override changed", LINE_INFO());
                Assert::IsTrue(changed != given(), L"override changed", LINE_INFO());
            }
            {
                // the same image, one of its channels
                auto changed = given();
                changed.channelOverride(MaterialChannel::Roughness)->imageChannel = raytracer::ImageChannel::Green;
                Assert::IsFalse(changed == given(), L"the override's image channel", LINE_INFO());
                Assert::IsTrue(changed != given(), L"the override's image channel", LINE_INFO());
            }
            {
                auto changed = given();
                changed.channelOverride(MaterialChannel::Emittance) = ChannelModel::normals();
                Assert::IsFalse(changed == given(), L"override added", LINE_INFO());
                Assert::IsTrue(changed != given(), L"override added", LINE_INFO());
            }
        }

        TEST_METHOD(overridesReplaceTheTypesChannel)
        {
            MaterialModel material;
            material.channelOverride(MaterialChannel::Diffusion) = ChannelModel::image("checker");
            Assert::IsTrue(material.effectiveChannel(MaterialChannel::Diffusion).kind == ChannelKind::Texture,
                           L"override", LINE_INFO());
            Assert::IsTrue(material.typeChannel(MaterialChannel::Diffusion).kind == ChannelKind::Constant,
                           L"the type's channel stays", LINE_INFO());
        }
    };
}
