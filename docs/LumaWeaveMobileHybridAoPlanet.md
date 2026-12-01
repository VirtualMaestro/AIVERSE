# LumaWeave — exact planetary terrain producer

Base 18439576f8842df3c8532c27b99c7aac1691c041. Source implementation; QA deferred.

The existing PlanetRenderer exposes a bounded complete finite body preflight. It counts and covers all six finest cube-sphere face leaves (including actual render skirts), admits primitive/triangle limits, warms up to 24 missing leaf buffers per call, and checks real GPU buffer residency. Initial contract is one dry, atmosphere-free, non-vegetated surface body, <=100000 metre radius, no cave cuts, power-of-two grid beyond 16 samples, supported exact depth replay. No collision proxies or simplified SDF substitute. Unsupported worlds keep CDLOD.

An admitted automatic capture renders the actual full leaf VB/IB stream with no horizon/frustum omission or geomorph. Its raw descriptors use the same chunk-relative float positions and SphereViewFrame rotation/translation as the ordinary draw. The same Planet shader supplies a depth-equal three-attachment HDR replay with exact attenuated ambient diffuse, signed oct normal and original colour; direct, dynamic light, rim and specular remain outside the AO correction. Fog-covered, malformed and non-HDR pixels refuse the sideband. The audited no-depth-write sky callback is non-occluding. Pipeline tier fallback mismatch, missing GPU resources and concurrent ordinary opaque meshes refuse the certified replay. This is a finite exact route, not large-planet regional CDLOD/STRATA parity.

Changed GamePlanetRender.h/.cpp and GamePlanetShaders.h. The next stage wires explicit primary host admission and settings. This commit alone does not enable AO on planets. No tests run; verify native shader compilation, all six faces, depth/colour parity, float precision and resource retirement before acceptance.
