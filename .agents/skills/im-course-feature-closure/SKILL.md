---
name: im-course-feature-closure
description: Complete one course-aligned C++ microservice feature from read-only call-chain audit through decisions, implementation, Linux validation, fast-forward merge, and handoff in this messaging-system repository. Use when the user asks to enter the next course stage, audit a teacher implementation, implement a server-side feature after semantic choices, finish Linux acceptance, or close and merge a feature branch. Do not use for isolated conceptual questions, single-error diagnosis without implementation, general Codex help, or unrelated UI/document work.
---

# Im Course Feature Closure

Complete exactly one reviewable course feature while preserving the repository's current architecture, collaboration ownership, test baseline, and learning record.

## 1. Establish the live baseline

1. Read the repository `AGENTS.md` completely and follow it as the authority for coding, Git, testing, and handoff rules.
2. Run `git status --short --branch` and read the current-task and collaboration sections of `TASKS.md` before editing.
3. Treat live Git state and `TASKS.md` as dynamic facts. Do not embed old commit hashes, branch names, test counts, passwords, or service endpoints in this skill.
4. Preserve unrelated and untracked files. Never read, edit, stage, delete, or disclose a file marked private or protected by repository instructions or the task board.
5. Work only on the current unique task. Stop if another participant owns overlapping files or existing changes overlap the requested feature.

## 2. Audit the course chain before coding

1. Identify the pinned teacher commit from repository documentation. Use course materials read-only and do not copy complete implementations or credentials.
2. Trace the public Protobuf structures, gateway trust boundary, service call order, data/external dependencies, current abstractions, assembly points, tests, and missing pieces.
3. Separate course facts, inferred risks, current project capabilities, and proposed project semantics.
4. Write or update one focused `docs/<feature>.md` when the audit is a project milestone. Link to the pinned course commit without reproducing course source.
5. Present only decisions that materially change security, consistency, compatibility, or delivery scope. Obtain the user's choice before implementation when such a choice remains unresolved.

## 3. Freeze one small implementation slice

1. Record serial ownership and accepted semantics in `TASKS.md`.
2. Create `feature/<name>` only after the audit and required user choices are complete, unless live repository instructions require another convention.
3. Record the stable test baseline, exact planned additions, formal dependencies, and explicit exclusions.
4. Keep later reliability or architecture improvements in `improve.md`; do not silently replace selected course behavior.

## 4. Implement the selected behavior

1. Use C++17 and repository naming/comment conventions. Add the required Simplified Chinese tail comment after every hand-written C++ function implementation; do not edit generated or third-party code for this purpose.
2. Prefix members of hand-written classes with `_`.
3. Introduce replaceable interfaces for external or process-bound dependencies when unit tests must run without live services.
4. Keep credentials out of source, configuration defaults, documentation, logs, tests, and commits. Use environment variables or local ignored configuration.
5. Make MySQL or another authoritative store decide concurrent uniqueness. Distinguish not-found, conflict, and storage failure when selected semantics require it.
6. Keep the change limited to the frozen slice. Do not implement gateway, Qt, reliability upgrades, or adjacent services early.

## 5. Verify locally in proportion to risk

1. Add success, dependency-failure, malformed-input, and boundary tests for the new behavior.
2. Update CMake and generated protocol dependencies explicitly. After changing CMake or public protocol files, require a clean configure and complete build in the formal Linux environment.
3. Run every locally available focused test and `git diff --check`.
4. Do not claim formal dependency validation from Windows when required Linux services or toolchains are unavailable.
5. Report compilation failures, external-service configuration failures, and behavioral test failures as different categories. Do not change production code merely to hide a missing credential or stopped service.

## 6. Complete Linux acceptance

1. Use the repository's documented Linux verification entry point and current environment-variable names. Never record secret values.
2. Require real dependency tests to execute when the milestone claims integration; do not accept unexpected skips.
3. Record the exact command, commit under test, total/pass/fail counts, label counts, elapsed time, exit code, and relevant dependency versions.
4. Treat a screenshot as evidence only when it shows the necessary result; request corresponding verbose failure output when a test fails.
5. Fix only confirmed code or test defects. If failure is environmental, provide the smallest diagnostic or recovery command and rerun unchanged code.

## 7. Close Git and documentation safely

1. Before staging, inspect complete status and diff. Stage an explicit file list and recheck `git diff --cached --name-only` plus `git diff --cached --check`.
2. Follow the repository's current authorization for commits, pushes, and merges. Never rewrite history or include unrelated/private files.
3. Push the feature branch, verify the tested commit and ancestor relationship, then use a fast-forward-only merge into `master` when authorized and safe.
4. Update only documents whose status changed, typically `README.md`, `TASKS.md`, the feature note, roadmap, and handoff note.
5. If documentation is the only change after the tested implementation commit, state that no additional code retest was needed; still run document diff checks.
6. Push `master`, then verify local/remote divergence is zero and no feature branch remains unmerged.

## 8. Hand off for learning

Lead with the result and report the final branch and commits, changed modules, exact tests and Linux result, selected semantics, deferred improvements, current risks, and next unique task.

When code changed, include a dynamic “建议阅读顺序” following the actual dependency flow: protocol/data structures, core implementation, assembly/call site, minimal success test, failure/boundary tests, then CMake/configuration/documentation. Explain what to inspect in each file and how it leads to the next step.

## Completion gates

Do not declare the feature complete until all applicable gates pass:

- course facts and project choices are clearly separated;
- required user choices are recorded;
- the frozen implementation and tests are complete;
- formal Linux validation passes without unintended skips;
- the tested commit reaches `master` through a verified safe relationship;
- documentation reflects the new baseline;
- protected and unrelated files remain untouched.
