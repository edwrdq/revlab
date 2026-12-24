# Iso-octane mechanism

`isooctane_sk143.yaml`: 143 species, 1178 reactions (elementary, three-body, falloff), Cantera YAML format.

- Science: C. S. Yoo, Z. Luo, T. Lu, H. Kim, J. H. Chen, "A DNS study of ignition characteristics of a lean iso-octane/air mixture under HCCI and SACI conditions", *Proc. Combust. Inst.* 34(2), 2985-2993, 2013. Cite this.
- File: `Mechanisms/isooctane_lu/mechanism.yaml` from https://github.com/AMReX-Combustion/PelePhysics, commit `b1063e4ad48373ab97a8a2741cc02cc8ffe573b7`, unchanged. That repository's licence is in `LICENSE-PelePhysics.txt`; keep it with the file.
- Contains N2 only as an inert gas, so NO needs the separate Zeldovich steps in `BUILD_PROMPT.md`.
- Units are declared in the file header. Read them, don't assume.
