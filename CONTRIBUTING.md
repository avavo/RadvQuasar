# Contributing

Discuss substantial changes in an issue before submitting a pull request. Include
the affected GPU model, build identity, expected behavior and reproducible tests.
Separate host checks from hardware validation and preserve negative results.

Follow the [build guide](quasar/BUILDING.md) and run the source identity and
relevant host tests. Keep changes focused and preserve upstream copyright and
license notices. Follow the contribution restrictions in `mesa/AGENTS.md` for
the vendored Mesa tree. Include the required AI-assistance trailer for changes
within that tree.

Do not submit proprietary firmware, vendor binaries, private device identifiers,
credentials or raw memory captures. Review the [security policy](SECURITY.md)
and [evidence policy](docs/validation-and-evidence.md) before publishing logs.
