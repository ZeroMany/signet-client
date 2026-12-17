# keepassx (the parts Signet uses)

The KeePass database reader that the desktop client's "Import from KeePass"
uses: `src/core`, `src/crypto`, `src/format`, `src/keys` and `src/streams`
from KeePassX, as it was in the nthdimtech/keepassx fork at commit
10b8e4e060edbed05353f8c4f563598fec0a3bc5.

It used to be a git submodule. It is kept here instead so it can be changed
along with the client, which it needed for Qt 6. The rest of KeePassX (its
own windows, auto-type, tests) isn't used and isn't included.

KeePassX is licensed under the GPL (see COPYING and the LICENSE files).
