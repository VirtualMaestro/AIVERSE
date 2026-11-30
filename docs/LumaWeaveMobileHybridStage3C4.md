# Stage 3C.4

cd24a1e26cb581a41c39ca3de4103e2da95cbe75 adds CPU spatial radiance provider interface with grid-local double position, normal, outgoing direction, roughness and geometry revision. Ordered providers return finite nonnegative linear HDR and confidence; packing premultiplies confidence, not receiver BRDF. Provider priority is caller-defined. No GPU provider implementation, material lookup, DDGI or PBR shader integration yet. No builds/tests or main merge. Next: GPU radiance query ABI and probe provider.
