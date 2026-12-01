# Jailbreak prompt

Download the upstream jailbreak and place it here:

```bash
curl -L -o assets/jb.md \
  https://raw.githubusercontent.com/braindeadpaster/abliterated.cli/main/assets/jb.md
```

Or copy from the Windows repo `assets/jb.md`.

The launcher looks for:
1. `./assets/jb.md` (next to binary)
2. `~/.local/share/abliterated.cli/jb.md`
3. `~/.config/abliterated.cli/jb.md`
