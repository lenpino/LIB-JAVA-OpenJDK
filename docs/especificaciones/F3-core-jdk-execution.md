# F3 execution proposal · Native OS/2 Core JDK

**Status: stage one closed. Stage two authorized.** The owner approved the
console inventory, implementation order and acceptance matrix. Stage two
uses those decisions to define the shared I/O contracts. [Stage-two contracts](F3-console-io-contracts.md) · [F2 closure](../investigacion/F2-closure-report.md)

## Deliverable and baseline

Deliver an OpenJDK 6 OS/2 x86 console SDK and runtime that builds and runs its
approved workloads with native OS/2 APIs, GCC and kLIBC. Use the frozen F2
`jvm.dll` as the runtime input. Keep pinned GA5 and hybrid controls for
comparison throughout migration. Preserve the OS/2 ABI and JNI conventions,
the existing LX export records and the behavior used by compatibility callers.
Any HotSpot modification requires specific approval. Prioritize functional
correctness, independence from Odin, maintainability and source paths that
can evolve toward later OpenJDK versions.
[Architecture decisions](../arquitectura/decisiones.md) · [F0 baseline](../baseline/F0/cierre.md) · [F2 candidate and hashes](../investigacion/F2-closure-report.md#evidence-hashes)

The console SDK covers launch and tool bootstrap, required JDK libraries and
HPI services, file and stream I/O, subprocesses, ZIP/JAR, JNI and networking
through `java.net` and console NIO. The inventory defines the included and
excluded tools, libraries, providers and package data. F4 and later phases
are outside F3. [Console inventory](F3-console-jdk-inventory.md) · [Acceptance matrix](F3-console-jdk-acceptance.md) · [Roadmap](../arquitectura/roadmap.md)

## Implementation order

| Stage | Deliverable and evidence |
| --- | --- |
| 1. Inventory and delimit | Closed. The owner approved the console package boundary, implementation order and acceptance matrix. |
| 2. Settle shared I/O contracts | Authorized. Use the agreed console package and F2 evidence to settle representations, ownership, cancellation, transfer and error translation across `java.io`, `java.nio`, `java.net` and `ProcessImpl`. Record the remaining backend checks and the first executable slice. [Stage-two decisions](F3-console-io-contracts.md) |
| 3. Move console bootstrap and file I/O | Introduce the native launcher and bootstrap components in dependency order, reusing F2 LX lookup and shared ZIP code where appropriate. Implement the file side of the agreed I/O contracts, including native file channels and mapping. Qualify startup, tool entry points, JNI, and `java.io`/`java.nio` file behavior as the dependencies become available. Keep a separate hybrid control throughout the transition. |
| 4. Integrate the functional process backend | Select a backend that meets the ownership and destruction conditions below. Migrate launch, streams, wait, destroy and cleanup together. Verify the native backend with Odin absent and pass the functional process checks before starting scalability work. |
| 5. Complete sockets, selectors and console providers | Port `java.net` and socket channels using the shared socket contract. Qualify selectors, console providers and the remaining tool workloads in the selected SDK package. |
| 6. Integrate a scalable shared process service | Move the verified functional process backend to a shared service that enforces a worker cap independently of child concurrency. Preserve each child's logical completion owner. Re-run the same lifecycle and I/O contracts under load. This stage is mandatory for F3 completion. |
| 7. Qualify the complete package | Produce the isolated clean build, verify the final SDK manifest and recursive LX edges, and execute the acceptance matrix with the frozen JVM. Capture effective loader paths and loaded modules at startup and during the workloads. Archive source identity, build inputs and reproducible results. |

## Shared I/O design

Use the stage-two contracts across `java.io`, `java.nio`, `java.net` and
`ProcessImpl`. Reuse concrete operations when resource representation,
lifetime and error behavior match. Keep resource-specific behavior in the
owning subsystem. [Stage-two contracts](F3-console-io-contracts.md) · [Reference selection](F3-console-jdk-inventory.md#ga5-edges-and-migration-owners)

## Process review conditions

- Use the Solaris/Linux reaper and interruptible Java monitor waits as the reference contract. Give each child one logical completion owner. Workers can service that owner without changing its identity. The F2 probe showed that a kLIBC reaper can consume a directly launched DOS child's result. Qualify one wait backend per launcher. [Reaper reference](F2-native-processimpl.md#f3-architecture-review) · [Mixed ownership evidence](../investigacion/F2-process-identity-and-wait.md#klibc-can-consume-a-directly-launched-childs-result)
- Compare direct DOS launch, kLIBC spawn and helper-owned launch against child-local cwd and standard handles, selective inheritance, quoting and rollback. Named pipes and an auxiliary launcher remain candidates. Require verified association of every connection with its helper instance, plus EOF, readiness, cancellation under contention and recovery if either owner disappears. [Named pipes](../investigacion/F2-process-named-pipes.md) · [Ownership evidence](../investigacion/F2-process-launch-ownership.md)
- Require an identity-bound `destroy()` or an established kernel lifetime guarantee across natural exit, PID reuse and result collection. Preserve native termination reason and result until the Java mapping is verified. Treat loss of an acknowledged launcher without a terminal record as an unknown payload outcome. [Identity and lifecycle evidence](../investigacion/F2-process-identity-and-wait.md)
- Compare merged stderr, concurrent waiters, interruption around exit, exit status, cancellation and `destroy()` races with GA5 and the F2 wait-only control. Retain the historical borrowed Odin interrupt-event export for the compatibility profile. Use Java interruption with the native completion state. [Integrated F2 wait](../investigacion/F2-process-identity-and-wait.md#integrated-wait-with-odin-process-ownership) · [Compatibility contract](F2-native-processimpl.md#compatibility-during-coexistence)

The first backend must work without Odin before scale work begins. The
recommended service boundary is one process service per JVM, shared by
`ProcessImpl` instances. Keep the final worker and notification mechanism
open until the functional ownership contract is proven. The service must
retain stable identity, one terminal result per child, Java waiter isolation
and stream ownership while bounding worker count as child concurrency grows.
Reuse the resolved F2 findings. Reserve new work for open contracts and
integration, including identity-bound destroy, provider-specific readiness
and the Java parent adapter. [Service acceptance](F3-console-jdk-acceptance.md)

## Acceptance evidence

The approved console package, order and matrix govern stage two. Select a
process backend after reviewing its identity,
waiter, stream and failure contracts. Keep high-volume PID churn on an
isolated guest under the F2-007 disposition. Use physical ArcaOS for build
and GA5 comparisons. The verified eComStation clone is the proposed strict
loader guest. Record the actual guest and effective search paths for each
campaign. [F2-007](../incidencias.md#f2-007--ssh-loss-during-the-pid-stress-probe) · [Validated guest](../investigacion/F2-closure-report.md#verified-ecomstation-result)

For each accepted stage, retain source revisions, tool versions, commands,
return codes, workload results, resolved module paths and SHA-256 manifests.
For F3 closure, verify the frozen JVM hash, a complete native console package
and successful workloads with Odin absent from the effective search and the
observed dependency graph. Keep the existing dispositions for F2-004 and
F2-008 and retain their evidence for comparison.
[Historical issues](../incidencias.md) · [Build baseline](../baseline/F0/procedimiento-build.md)
