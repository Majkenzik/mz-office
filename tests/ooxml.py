"""An independent OOXML fixture. Build from the XML parts, without Writer."""

from pathlib import Path
import sys
import xml.etree.ElementTree as ET
import zipfile

WORD = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
REL = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
PACKAGE = "http://schemas.openxmlformats.org/package/2006/relationships"
CONTENT = "application/vnd.openxmlformats-officedocument.wordprocessingml"


def create(path):
    with zipfile.ZipFile(path, "x", zipfile.ZIP_DEFLATED) as pkg:
        pkg.writestr("[Content_Types].xml", f"""<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
  <Default Extension="xml" ContentType="application/xml"/>
  <Override PartName="/word/document.xml" ContentType="{CONTENT}.document.main+xml"/>
  <Override PartName="/word/header1.xml" ContentType="{CONTENT}.header+xml"/>
</Types>""")
        pkg.writestr("_rels/.rels", f"""<Relationships xmlns="{PACKAGE}">
  <Relationship Id="rId1" Type="{REL}/officeDocument" Target="word/document.xml"/>
</Relationships>""")
        pkg.writestr("word/_rels/document.xml.rels", f"""<Relationships xmlns="{PACKAGE}">
  <Relationship Id="rId1" Type="{REL}/header" Target="header1.xml"/>
</Relationships>""")
        pkg.writestr("word/header1.xml", f"""<w:hdr xmlns:w="{WORD}">
  <w:p><w:r><w:t>Pracownia · Łódź</w:t></w:r></w:p>
</w:hdr>""")
        pkg.writestr("word/document.xml", f"""<w:document xmlns:w="{WORD}" xmlns:r="{REL}">
  <w:body>
    <w:p><w:r><w:rPr><w:b/></w:rPr><w:t>Raport</w:t></w:r></w:p>
    <w:tbl>
      <w:tblPr><w:tblW w:w="6400" w:type="dxa"/></w:tblPr>
      <w:tblGrid><w:gridCol w:w="3200"/><w:gridCol w:w="3200"/></w:tblGrid>
      <w:tr>
        <w:tc><w:p><w:r><w:t>Pozycja</w:t></w:r></w:p></w:tc>
        <w:tc><w:p><w:r><w:t>Kwota</w:t></w:r></w:p></w:tc>
      </w:tr>
      <w:tr>
        <w:tc><w:p><w:r><w:t>Druk</w:t></w:r></w:p></w:tc>
        <w:tc><w:p><w:r><w:t>730 zł</w:t></w:r></w:p></w:tc>
      </w:tr>
    </w:tbl>
    <w:p/>
    <w:sectPr><w:headerReference w:type="default" r:id="rId1"/></w:sectPr>
  </w:body>
</w:document>""")


def check(path):
    ns = {"w": WORD}
    with zipfile.ZipFile(path) as pkg:
        if pkg.testzip():
            raise ValueError("Invalid DOCX archive")
        doc = ET.fromstring(pkg.read("word/document.xml"))
        cells = doc.findall(".//w:tbl/w:tr/w:tc", ns)
        if ["".join(c.itertext()).strip() for c in cells] != ["Pozycja", "Kwota", "Druk", "730 zł"]:
            raise ValueError("Table changed")
        if "Wersja 2. Raport" not in "".join(doc.itertext()):
            raise ValueError("Missing or incomplete edits")
        if doc.find(".//w:p/w:r/w:rPr/w:b", ns) is None:
            raise ValueError("Bold formatting missing")
        headers = [n for n in pkg.namelist() if n.startswith("word/header") and n.endswith(".xml")]
        if not any("Pracownia · Łódź" in "".join(ET.fromstring(pkg.read(h)).itertext()) for h in headers):
            raise ValueError("Header missing")


if __name__ == "__main__":
    {"create": create, "check": check}[sys.argv[1]](Path(sys.argv[2]))
