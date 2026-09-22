import argparse
import json
import math
from datetime import datetime
from pathlib import Path

import serial


EXPECTED_DIMENSION = 128
MODEL_NAME = "mobilefacenet_int8_faces"


def save_template(path: Path, name: str, embedding: list[float]) -> None:
    if path.exists():
        gallery = json.loads(path.read_text(encoding="utf-8"))
    else:
        gallery = {
            "format_version": 1,
            "model": MODEL_NAME,
            "embedding_dimension": EXPECTED_DIMENSION,
            "people": [],
        }

    record = {
        "name": name,
        "samples": 10,
        "created_at": datetime.now().astimezone().isoformat(
            timespec="seconds"
        ),
        "embedding": embedding,
    }

    for index, person in enumerate(gallery["people"]):
        if person["name"] == name:
            gallery["people"][index] = record
            break
    else:
        gallery["people"].append(record)

    temporary_path = path.with_suffix(".tmp")
    temporary_path.write_text(
        json.dumps(gallery, indent=2),
        encoding="utf-8",
    )
    temporary_path.replace(path)


def parse_template(line: str) -> list[float]:
    fields = line.split(",")

    if len(fields) < 3 or fields[0] != "FACEID_TEMPLATE":
        raise ValueError("invalid FACEID_TEMPLATE message")

    dimension = int(fields[1])
    embedding = [float(value) for value in fields[2:]]

    if dimension != EXPECTED_DIMENSION:
        raise ValueError(f"unexpected dimension: {dimension}")

    if len(embedding) != dimension:
        raise ValueError(
            f"expected {dimension} values, received {len(embedding)}"
        )

    norm = math.sqrt(sum(value * value for value in embedding))

    if not math.isfinite(norm) or norm < 1.0e-12:
        raise ValueError(f"invalid L2 norm: {norm}")

    print(f"Received {dimension}-D embedding, L2 norm={norm:.6f}")

    return [value / norm for value in embedding]


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="COM3")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument(
        "--output",
        type=Path,
        default=Path(__file__).with_name("board_gallery.json"),
    )
    args = parser.parse_args()

    port = serial.Serial()
    port.port = args.port
    port.baudrate = args.baud
    port.bytesize = serial.EIGHTBITS
    port.parity = serial.PARITY_NONE
    port.stopbits = serial.STOPBITS_ONE
    port.timeout = 0.5
    port.dtr = False
    port.rts = False
    port.open()

    print(f"Listening on {args.port} at {args.baud} baud")
    print("Press KEY0 on the board to start enrollment")

    try:
        while True:
            raw_line = port.readline()

            if not raw_line:
                continue

            line = raw_line.decode("utf-8", errors="ignore").strip()

            if not line:
                continue

            if not line.startswith("FACEID_TEMPLATE,"):
                print(line)
                continue

            embedding = parse_template(line)

            name = input("Person name: ").strip()
            if not name:
                raise ValueError("name cannot be empty")

            save_template(args.output, name, embedding)
            print(f"Saved {name} to {args.output}")
            break
    finally:
        port.close()


if __name__ == "__main__":
    main()