# psxrecomp patches not upstream yet

This branch pins the `psxrecomp` submodule to the public `micro-maniacs` branch of
[Taktloss/psxrecomp](https://github.com/Taktloss/psxrecomp/tree/micro-maniacs). Framework
changes that are not there yet are kept here as patches.

| Patch | What it does | Needed for |
|---|---|---|
| `0001-runtime-optionally-attach-the-second-multitap-later.patch` | `PSX_MTAP_DUAL_AFTER=fmv` keeps the second multitap unplugged until the intro video ends, then plugs it in | the experimental 8-player build (`-DMM_MAX_PLAYERS=8`) only |

Apply with `git -C psxrecomp am ../patches/psxrecomp/<patch>`; the default build does not need them.
