#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
python3 Tools/R520/preflight.py
python3 Tools/R520/test_combat.py Source/JumpRift
# Exercise the real HUD fragments with a deterministic substitute canvas.
sed -n '/if (TutorialPage == 3 && LessonDetail != 5)/,/^    }$/p' Source/JumpRift/RiftTutorial.cpp > "$out/challenge.inl"
sed -n '/if (Hit.A >= 300 && Hit.A <= 309)/,/^            }\r*$/p' Source/JumpRift/RiftFront.cpp > "$out/challenge_actions.inl"
for name in trials edges reactions menu; do
    g++ -std=c++20 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -I"$out" -ISource/JumpRift "Tools/R520/$name.cpp" -o "$out/$name"
    "$out/$name"
done
