#pragma once

// The fork's own repository. The update check, the release downloads and every help link name
// it through these macros, so the app never sends its users to the upstream project it was
// forked from: an upstream release would otherwise show up as an update for this one.
#define VEYRA_PROJECT_REPO "firufiruslay/FIRUFLOW-DLSS5"
#define VEYRA_PROJECT_URL "https://github.com/" VEYRA_PROJECT_REPO
