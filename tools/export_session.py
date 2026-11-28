#!/usr/bin/env python3
"""Saves the work session of Crush in a file that can be read and searched.

Crush keeps the session in the database .crush/crush.db. This script writes it
as a markdown file: the words of the user and of the assistant, and with
--full also the calls of the tools and what they answered.

    python3 tools/export_session.py                      # the conversation
    python3 tools/export_session.py --full               # with the tools
    python3 tools/export_session.py --output notes.md    # into another file
"""

from __future__ import annotations

import argparse
import datetime
import json
import pathlib
import sqlite3
import sys

DEFAULT_DB = pathlib.Path(".crush/crush.db")
DEFAULT_OUTPUT = pathlib.Path("docs/session-log.md")


def newest_session(connection: sqlite3.Connection) -> tuple[str, str] | None:
    row = connection.execute(
        "SELECT id, title FROM sessions WHERE message_count > 1"
        " ORDER BY updated_at DESC LIMIT 1"
    ).fetchone()

    return (row[0], row[1]) if row else None


def text_of(parts: list[dict], kind: str) -> list[str]:
    texts: list[str] = []

    for part in parts:
        if part.get("type") != kind:
            continue

        data = part.get("data") or {}

        if isinstance(data, dict):
            value = data.get("text")
            if isinstance(value, str) and value.strip():
                texts.append(value.strip())

    return texts


def tool_calls_of(parts: list[dict]) -> list[dict]:
    calls: list[dict] = []

    for part in parts:
        if part.get("type") != "tool_call":
            continue

        data = part.get("data") or {}

        if isinstance(data, dict):
            calls.append(data)

    return calls


def tool_results_of(parts: list[dict]) -> list[dict]:
    results: list[dict] = []

    for part in parts:
        if part.get("type") != "tool_result":
            continue

        data = part.get("data") or {}

        if isinstance(data, dict):
            results.append(data)

    return results


def short(value: str, limit: int = 600) -> str:
    value = value.strip()

    if len(value) <= limit:
        return value

    return value[:limit] + f"\n... ({len(value) - limit} more characters)"


def export(database: pathlib.Path, output: pathlib.Path, full: bool) -> int:
    if not database.is_file():
        print(f"the database {database} does not exist", file=sys.stderr)
        return 1

    connection = sqlite3.connect(f"file:{database}?mode=ro", uri=True)

    session = newest_session(connection)

    if session is None:
        print("no session in the database", file=sys.stderr)
        return 1

    session_id, title = session

    messages = connection.execute(
        "SELECT role, parts, created_at FROM messages WHERE session_id = ?"
        " ORDER BY created_at, rowid",
        (session_id,),
    ).fetchall()

    output.parent.mkdir(parents=True, exist_ok=True)

    with output.open("w", encoding="utf-8") as target:
        target.write("# The work session of Crush\n\n")
        target.write(f"- the session: `{session_id}`\n")
        target.write(f"- the title: {title}\n")
        target.write(f"- the messages: {len(messages)}\n")
        target.write(f"- written: {datetime.datetime.now().isoformat(timespec='seconds')}\n\n")
        target.write(
            "The conversation of the user and of the assistant, the calls of the tools"
            " are in the parts that are marked with a tool.\n\n---\n\n")

        for role, parts_json, created_at in messages:
            try:
                parts = json.loads(parts_json)
            except json.JSONDecodeError:
                continue

            if role not in ("user", "assistant"):
                if not full:
                    continue

            stamp = ""
            if isinstance(created_at, (int, float)):
                stamp = datetime.datetime.fromtimestamp(created_at).strftime("%Y-%m-%d %H:%M:%S")

            for text in text_of(parts, "text"):
                heading = "## The user" if role == "user" else "## The assistant"

                target.write(f"{heading} ({stamp})\n\n{text}\n\n")

            if not full:
                continue

            for call in tool_calls_of(parts):
                name = call.get("name", "tool")
                arguments = call.get("input", "")

                target.write(
                    f"### The tool {name}\n\n```\n{short(str(arguments), 1200)}\n```\n\n")

            for result in tool_results_of(parts):
                name = result.get("name", "tool")
                content = result.get("content", "")

                target.write(
                    f"### The answer of {name}\n\n```\n{short(str(content), 1200)}\n```\n\n")

    size = output.stat().st_size

    print(f"{output} was written: {size} bytes, {len(messages)} messages")

    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--database", type=pathlib.Path, default=DEFAULT_DB, help="the database of Crush")
    parser.add_argument("--output", type=pathlib.Path, default=DEFAULT_OUTPUT, help="the file that is written")
    parser.add_argument("--full", action="store_true", help="write the calls of the tools as well")
    arguments = parser.parse_args()

    return export(arguments.database, arguments.output, arguments.full)


if __name__ == "__main__":
    sys.exit(main())
