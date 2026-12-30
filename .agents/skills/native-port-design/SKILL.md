---
name: native-port-design
description: Design or review a native OpenJDK component for OS/2 without Odin, including subsystem migrations, backend selection, new Java versions, and ABI or runtime integration decisions.
---

# Native OpenJDK port design

## Establish the contract

1. Read the current phase and its approved acceptance criteria in `docs/arquitectura/roadmap.md`, `docs/arquitectura/decisiones.md` and the applicable files under `docs/especificaciones/`. Read only the relevant portions. For F3 start with `F3-core-jdk-execution.md`, `F3-console-io-contracts.md` and the applicable F3 acceptance check.
2. Identify the Java-visible behavior, native callers and ABI, resource owner, lifetime, error and concurrency contracts. Distinguish a requirement from historical behavior of the hybrid port. Identify the minimal executable slice and the boundary that must remain compatible.
3. Protect accepted inputs. In F3 the archived F2 JVM is immutable unless the owner explicitly approves a separately proposed change. Keep native and hybrid profiles distinct. Do not infer native correctness from the hybrid control.

## Choose a backend

- Use the existing OS/2 port to preserve OS/2 names, paths, launch behavior, LX exports, calling conventions and other platform-specific contracts. Compare the closest OpenJDK Windows, Linux and Solaris implementations for the same version and call path; do not copy an entire backend by default.
- Consult `os2-technical-reference` for the relevant APIs and previously validated behavior. Prefer native OS/2 facilities or a supported kLIBC/LIBCx service when they satisfy the contract. An existing native library is an acceptable dependency; inspect the actual integration and initialization requirements before adopting it.
- Compare at least the credible alternatives: direct native API, available runtime/library, and reuse of another platform's design. State why a relevant alternative is unsuitable. Prefer minimal justified changes, not a new Win32 compatibility layer or an abstraction that merely disguises incompatible resources.
- For common I/O, share concrete operations only where representation, ownership, lifetime and error behavior agree. Keep OS/2 HFILEs, kLIBC descriptors, sockets and process identities explicit. Include aliases, concurrent close, cancellation, error paths and rollback as appropriate. Do not use a numeric PID/TID as a stable reference without a proven lifetime guarantee.
- Preserve the Java service contract independently of possible bugs in Odin or a historical implementation. Record deviations from the reference and their evidence. For asynchronous completion distinguish logical completion, ownership retirement and physical termination; for mappings distinguish visibility, writeback and persistence. Do not claim durability based only on a successful transfer.
- Keep platform-specific changes localized and leave shared Java/OpenJDK sources unchanged where their existing contracts suffice. Favor an implementation that can evolve to later JDK versions, without speculative generalization. Establish correctness before optimization; keep mandatory scalability criteria (such as shared process service worker bounds) in the relevant phase.

## Implement and review

Select the smallest coherent increment that can be exercised against the frozen or approved baseline. Use existing tests and `arcaos-validation`. Add a targeted test only for a new or unresolved contract. For blockers use `migration-blocker-resolution`. Preserve failure evidence and the previous working candidate.

For a design review, deliver:
- contract, consumers and selected profile;
- alternatives, supporting evidence and recommended design;
- affected source/ABI/dependency boundary, unresolved assumptions and acceptance cases;
- any explicit owner decision required before implementation.

For an authorized implementation, record the same decisions in the existing project documents rather than duplicating them in the skill. Do not change a frozen component, enlarge the package scope or start a later phase without approval. Keep reports concise and distinguish validated facts, source observations and hypotheses.
