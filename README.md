# swg-ninja-client (mirror)

Read-only mirror of <https://gitlab.com/pjmagee/swg-ninja-client>, a fork of
<https://gitlab.com/swgninja/swg-ninja-client> (reconstructed Star Wars Galaxies Pre-CU client for Windows).

Development happens on the GitLab fork; fixes go upstream as merge requests to swgninja.

| Branch     | Content                                                     |
|------------|-------------------------------------------------------------|
| `improved` | fork `improved` (64-bit, DXVK, optional improvements)       |
| `original` | fork `original` (32-bit)                                     |
| other branches | any branch pushed to the GitLab fork (e.g. fix branches) |
| `mirror-sync` | this README and the sync workflow only                  |

`.github/workflows/mirror.yml` force-pushes every branch and tag from the GitLab fork here every 3 hours
(or on demand: Actions → *Mirror from GitLab* → *Run workflow*). Commits made directly here are overwritten.
