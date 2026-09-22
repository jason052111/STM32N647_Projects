import argparse
import json
import math
from pathlib import Path


DIMENSION = 128
NAME_SIZE = 32
REPO_ROOT = Path(__file__).resolve().parents[2]
DEFAULT_OUTPUT = (
    REPO_ROOT
    / "Projects/99_Applications/991_AI_People_Detection"
    / "Appli/Core/Src/face_gallery_generated.inc"
)


def c_float(value: float) -> str:
    text = format(value, ".9g")
    if "." not in text and "e" not in text.lower():
        text += ".0"
    return text + "f"


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--input",
        type=Path,
        default=Path(__file__).with_name("board_gallery.json"),
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=DEFAULT_OUTPUT,
    )
    args = parser.parse_args()

    gallery = json.loads(args.input.read_text(encoding="utf-8"))

    if gallery.get("embedding_dimension") != DIMENSION:
        raise ValueError("gallery must contain 128-D embeddings")

    people = gallery.get("people", [])
    if not people:
        raise ValueError("gallery contains no people")

    lines = [
        "const face_gallery_entry_t g_face_gallery[] = {",
    ]

    for person in people:
        name = person["name"]
        embedding = [float(value) for value in person["embedding"]]

        if not name.isascii():
            raise ValueError("names must currently use ASCII")

        if len(name.encode("ascii")) >= NAME_SIZE:
            raise ValueError(f"name is too long: {name}")

        if len(embedding) != DIMENSION:
            raise ValueError(f"{name} does not have 128 values")

        norm = math.sqrt(sum(value * value for value in embedding))
        if not math.isfinite(norm) or abs(norm - 1.0) > 0.01:
            raise ValueError(f"{name} has invalid L2 norm: {norm}")

        lines.append("    {")
        lines.append(f"        .name = {json.dumps(name)},")

        lines.append("        .embedding = {")
        for offset in range(0, DIMENSION, 4):
            values = ", ".join(
                c_float(value)
                for value in embedding[offset:offset + 4]
            )
            lines.append(f"            {values},")
        lines.append("        },")
        lines.append("    },")

    lines.extend([
        "};",
        "",
        "const uint32_t g_face_gallery_count =",
        "    (uint32_t)(sizeof(g_face_gallery) / sizeof(g_face_gallery[0]));",
        "",
    ])

    args.output.write_text("\n".join(lines), encoding="ascii")
    print(f"Generated {len(people)} entries: {args.output}")


if __name__ == "__main__":
    main()