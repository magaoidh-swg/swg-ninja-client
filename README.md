# swg-ninja-client (mirror)

Read-only mirror of <https://gitlab.com/swgninja/swg-ninja-client>, the source of a reconstructed
Star Wars Galaxies Pre-CU client for Windows.

| Branch     | Content                                                     |
|------------|-------------------------------------------------------------|
| `improved` | upstream `improved` (64-bit, DXVK, optional improvements)   |
| `original` | upstream `original` (32-bit)                                 |
| `mirror-sync` | this README and the sync workflow only                  |

`.github/workflows/mirror.yml` force-pushes every upstream branch and tag here every 3 hours
(or on demand: Actions → *Mirror from GitLab* → *Run workflow*). Any commits made directly to
`improved` or `original` will be overwritten. Work on your own branches.
