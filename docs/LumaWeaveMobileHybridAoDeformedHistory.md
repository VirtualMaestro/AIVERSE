# LumaWeave — GPU-derived reactive bounds for deformed geometry

Base: 24da5deb4704bac89872fba585a038c791c6362c. Feature development only; QA deferred.

The optional deformed reactive mode marks actual accepted pose jobs (skinning, baked palettes, sparse morphs and VIVID compute vertex streams) in the published snapshot. No approximate CPU pose bounds are used. Rigid models retain the existing exact old/new reactive proof. Up to 128 pose instances are supported by this initial optional temporal mode; exceeding the limit invalidates temporal proof, not raw AO or geometry capture. A missing/malformed source, raw/custom/alpha/partial producer, or geometry substitution cannot certify this mode. GPU snapshot proof carries exact instance IDs, which the regional owner translates to current, sorted, fence-pinned TLAS leaf indices. A zero-pose frame is still a valid empty set when this mode is requested, allowing the next stage to account for objects removed since the preceding frame.

This commit implements capture and publication metadata, not temporal consumption. The next stage reduces the current TLAS leaf bounds on GPU into the history allocation, preserving old occupied bounds across allocation reuse, and rejects affected history. No GPU readback, duplicate pose evaluation, new BLAS or geometry-cache revision change. No tests run, no main merge.
