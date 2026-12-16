#!/usr/bin/env python3
"""Check circle relationships from Buddy drawing commands, without using app code."""

import argparse
import json
import math
import sys
from pathlib import Path


DEFAULT_CHECKS = Path(__file__).with_name("circle_relation_fixtures.json")
EPSILON = 1e-6


def load_json(path):
    with path.open(encoding="utf-8") as source:
        return json.load(source)


def finite_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(value)


def circle_relation(first, second):
    distance = math.hypot(first[0] - second[0], first[1] - second[1])
    radius_difference = abs(first[2] - second[2])
    radius_sum = first[2] + second[2]
    if distance >= radius_sum - EPSILON:
        kind = "externally tangent" if abs(distance - radius_sum) <= EPSILON else "separate"
    elif distance <= radius_difference + EPSILON:
        kind = "contained" if distance < radius_difference - EPSILON else "internally tangent"
    else:
        kind = "partially overlapping"
    return distance, kind


def inside(point, circle):
    return math.hypot(point[0] - circle[0], point[1] - circle[1]) <= circle[2] + EPSILON


def describe_relation(first, second, relation, tolerance):
    distance, kind = circle_relation(first, second)
    if relation == "partial_overlap":
        valid = kind == "partially overlapping"
        detail = (
            f"distance={distance:.1f}, radii={first[2]:g} and {second[2]:g}; "
            "partial overlap requires |r1-r2| < distance < r1+r2"
        )
    else:
        radius_sum = first[2] + second[2]
        valid = abs(distance - radius_sum) <= tolerance
        detail = (
            f"distance={distance:.1f}, radii sum={radius_sum:g}; "
            f"external touching requires distance within {tolerance:g} of the radii sum"
        )
    return valid, kind, detail


def check_case(results, case_id, checks):
    cases = results.get("cases") if isinstance(results, dict) else None
    if not isinstance(cases, list):
        return False, [ "results file must contain a cases array" ]

    case = next(
        (candidate for candidate in cases
         if isinstance(candidate, dict) and candidate.get("id") == case_id),
        None,
    )
    if case is None:
        return False, [f"case ID {case_id!r} was not found"]

    if not isinstance(checks, dict) or not isinstance(checks.get("checks"), dict):
        return False, ["checks file must contain a checks object"]
    specification = checks["checks"].get(case_id)
    if not isinstance(specification, dict):
        return False, [f"no explicit relationship test case is defined for {case_id!r}"]
    relation = specification.get("relationship")
    if relation not in ("partial_overlap", "external_touch"):
        return False, [f"unsupported relationship in test case {case_id!r}: {relation!r}"]
    marker_spec = specification.get("marker")
    if marker_spec is not None and (
            not isinstance(marker_spec, dict) or not isinstance(marker_spec.get("text"), str) or
            marker_spec.get("inside") != "both"):
        return False, [f"unsupported marker requirement in test case {case_id!r}; expected a text marker inside both circles"]
    tolerance = specification.get("tolerance", 0.5)
    if not finite_number(tolerance) or tolerance < 0:
        return False, [f"invalid touching tolerance in test case {case_id!r}"]

    circles = []
    markers = []
    malformed = []
    steps = case.get("steps")
    if not isinstance(steps, list):
        return False, ["case has no steps array containing drawing commands"]

    for step_index, step in enumerate(steps, start=1):
        draw = step.get("draw") if isinstance(step, dict) else None
        if not isinstance(draw, list):
            malformed.append(f"step {step_index} has no draw-command array")
            continue
        for command in draw:
            if not isinstance(command, list) or not command:
                continue
            operation = command[0]
            if operation == "circle":
                if (len(command) != 4 or
                        not all(finite_number(value) for value in command[1:]) or
                        command[3] <= 0):
                    malformed.append(f"step {step_index} has an invalid circle command: {command!r}")
                    continue
                circles.append((float(command[1]), float(command[2]), float(command[3])))
            elif operation == "text":
                if (len(command) != 4 or not finite_number(command[1]) or
                        not finite_number(command[2]) or not isinstance(command[3], str)):
                    malformed.append(f"step {step_index} has an invalid text command: {command!r}")
                    continue
                if "marker" in specification and command[3] == specification["marker"].get("text"):
                    markers.append((float(command[1]), float(command[2]), command[3]))

    reasons = list(malformed)
    if len(circles) < 2:
        reasons.append(f"expected at least two circles; found {len(circles)}")
        return False, reasons

    if marker_spec is not None and not markers:
        reasons.append(f"no text marker {marker_spec.get('text')!r} was found in the drawing commands")

    pairs = []
    for left_index, first in enumerate(circles):
        for right_index in range(left_index + 1, len(circles)):
            second = circles[right_index]
            relation_ok, kind, detail = describe_relation(
                first, second, relation, float(tolerance)
            )
            marker_results = []
            if marker_spec is not None:
                for marker in markers:
                    in_first = inside(marker, first)
                    in_second = inside(marker, second)
                    marker_results.append((marker, in_first, in_second))
            marker_ok = marker_spec is None or any(a and b for _, a, b in marker_results)
            pairs.append((left_index + 1, right_index + 1, relation_ok, marker_ok, kind, detail, marker_results))

    if any(relation_ok and marker_ok for _, _, relation_ok, marker_ok, *_ in pairs) and not malformed:
        return True, []

    for left_number, right_number, relation_ok, _, kind, detail, marker_results in pairs:
        if not relation_ok:
            if relation == "partial_overlap":
                reasons.append(
                    f"circles #{left_number} and #{right_number} are {kind} ({detail})"
                )
            else:
                reasons.append(
                    f"circles #{left_number} and #{right_number} are {kind}, not externally touching ({detail})"
                )

    if marker_spec is not None:
        marker_failures = []
        for left_number, right_number, _, marker_ok, _, _, marker_results in pairs:
            if marker_ok:
                continue
            first = circles[left_number - 1]
            second = circles[right_number - 1]
            for marker, in_first, in_second in marker_results:
                if in_first and in_second:
                    continue
                outside = []
                if not in_first:
                    distance = math.hypot(marker[0] - first[0], marker[1] - first[1])
                    outside.append(f"circle #{left_number} (distance {distance:.1f} > radius {first[2]:g})")
                if not in_second:
                    distance = math.hypot(marker[0] - second[0], marker[1] - second[1])
                    outside.append(f"circle #{right_number} (distance {distance:.1f} > radius {second[2]:g})")
                marker_failures.append(
                    f"marker {marker[2]!r} at ({marker[0]:g},{marker[1]:g}) is outside "
                    + " and ".join(outside)
                )
        reasons.extend(marker_failures)

    if not reasons:
        reasons.append("drawing commands do not satisfy the explicit relationship test")
    return False, reasons


def main():
    parser = argparse.ArgumentParser(
        description="Check requested circle geometry using only recorded draw commands."
    )
    parser.add_argument("results_file", type=Path, help="Buddy results JSON file")
    parser.add_argument("case_id", help="case ID to check")
    parser.add_argument(
        "--checks", type=Path, default=DEFAULT_CHECKS,
        help=f"explicit relationship test cases (default: {DEFAULT_CHECKS.name})",
    )
    args = parser.parse_args()

    try:
        results = load_json(args.results_file)
        checks = load_json(args.checks)
    except (OSError, json.JSONDecodeError) as error:
        print(f"ERROR: {error}", file=sys.stderr)
        return 2

    passed, reasons = check_case(results, args.case_id, checks)
    if passed:
        print(f"PASS {args.case_id}: drawing commands satisfy the explicit circle relationship test.")
        return 0

    print(f"FAIL {args.case_id}:")
    for reason in reasons:
        print(f"- {reason}")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
