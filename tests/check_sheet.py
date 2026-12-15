"""Verify the synthetic Calc workbook after reopening and exporting it to FODS."""

import sys
import xml.etree.ElementTree as ET

filename, value = sys.argv[1:]
ns = {
    key: f"urn:oasis:names:tc:opendocument:xmlns:{key}:1.0"
    for key in ("office", "table", "text")
}
office = "{" + ns["office"] + "}"
table = "{" + ns["table"] + "}"


def check(field, actual, expected):
    if actual != expected:
        sys.exit(f"{filename} — {field}: expected {expected!r}, got {actual!r}")


book = ET.parse(filename)
sheets = book.findall("./office:body/office:spreadsheet/table:table", ns)
check("sheets", [s.get(table + "name") for s in sheets], ["Plan", "Dane"])
rows = sheets[0].findall("table:table-row", ns)
for index, expected in enumerate([int(value), 3, int(value) + 3]):
    cell = rows[index].find("table:table-cell", ns)
    check(f"A{index + 1} type", cell.get(office + "value-type"), "float")
    check(f"A{index + 1}", cell.get(office + "value"), str(expected))
check("A3 formula", rows[2][0].get(table + "formula"), "of:=SUM([.A1:.A2])")
date = rows[0].findall("table:table-cell", ns)[1]
check("B1 type", date.get(office + "value-type"), "date")
check("B1 value", date.get(office + "date-value"), "2026-12-15")
check("B1 display", date.findtext("text:p", namespaces=ns), "2026-12-15")
city = sheets[1].findtext("table:table-row/table:table-cell/text:p", namespaces=ns)
check("Dane.A1", city, "Łódź")
