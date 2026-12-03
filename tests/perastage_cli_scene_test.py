#!/usr/bin/env python3
"""Exercise the real external scene workflow and its publication guarantees."""

from __future__ import annotations

import hashlib
import io
import json
import subprocess
import sys
import tempfile
import zipfile
import xml.etree.ElementTree as ET
from pathlib import Path


SCENE_XML = """<?xml version="1.0" encoding="UTF-8"?>
<GeneralSceneDescription verMajor="1" verMinor="6">
  <UserData/>
  <Scene><Layers><Layer uuid="11111111-1111-4111-8111-111111111111">
    <Name>Layer</Name><ChildList><Fixture uuid="22222222-2222-4222-8222-222222222222">
      <Name>Fixture</Name><Matrix>{1,0,0}{0,1,0}{0,0,1}{0,0,0}</Matrix>
      <FixtureID>1</FixtureID><FixtureIDNumeric>1</FixtureIDNumeric>
      <GDTFSpec>fixture.gdtf</GDTFSpec><GDTFMode>Mode</GDTFMode>
    </Fixture></ChildList>
  </Layer></Layers></Scene>
</GeneralSceneDescription>
"""


def run(cli: Path, *args: str) -> subprocess.CompletedProcess[str]:
    """Run one CLI command with captured stable text streams."""
    return subprocess.run([str(cli), *args], text=True, capture_output=True)


def digest(path: Path) -> str:
    """Return a byte-for-byte source or destination fingerprint."""
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> int:
    """Verify mutation, ordering, resource retention, and failure safety."""
    cli = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        source = root / "source.mvr"
        output = root / "output.mvr"
        fixture_bytes = io.BytesIO()
        with zipfile.ZipFile(fixture_bytes, "w") as fixture_archive:
            fixture_archive.writestr(
                "description.xml",
                '<GDTF DataVersion="1.2"><FixtureType Name="Fixture" '
                'Manufacturer="Test" FixtureTypeID="33333333-3333-4333-8333-333333333333">'
                '<AttributeDefinitions/><Wheels/><PhysicalDescriptions/>'
                '<Models/><Geometries/><DMXModes><DMXMode Name="Mode" '
                'Geometry=""/></DMXModes></FixtureType></GDTF>')
        with zipfile.ZipFile(source, "w") as archive:
            archive.writestr("GeneralSceneDescription.xml", SCENE_XML)
            archive.writestr("fixture.gdtf", fixture_bytes.getvalue())
        source_digest = digest(source)

        selection_output = root / "selection.mvr"
        selection = run(cli, "scene", str(source), "--output",
                        str(selection_output), "--command", "f 1", "--json")
        assert selection.returncode == 0, selection.stderr
        selection_json = json.loads(selection.stdout)
        assert selection_json["scene_changed"] is False
        assert selection_json["selection_changed"] is True

        clear_output = root / "clear.mvr"
        clear = run(cli, "scene", str(source), "--output", str(clear_output),
                    "--command", "clear", "--json")
        assert clear.returncode == 0, clear.stderr
        assert json.loads(clear.stdout)["scene_changed"] is False

        zero_source = root / "zero-identifiers.mvr"
        zero_output = root / "zero-output.mvr"
        zero_xml = SCENE_XML.replace('<FixtureID>1</FixtureID>',
                                    '<FixtureID>  F &amp; 0  </FixtureID>').replace(
            '<FixtureIDNumeric>1</FixtureIDNumeric>',
            '<FixtureIDNumeric>0</FixtureIDNumeric><UnitNumber>0</UnitNumber>')
        with zipfile.ZipFile(zero_source, 'w') as archive:
            archive.writestr('GeneralSceneDescription.xml', zero_xml)
            archive.writestr('fixture.gdtf', fixture_bytes.getvalue())
        zero = run(cli, 'scene', str(zero_source), '--output', str(zero_output),
                   '--command', 'clear', '--json')
        assert zero.returncode == 0, zero.stderr
        assert json.loads(zero.stdout)['output_published'] is True
        with zipfile.ZipFile(zero_output) as archive:
            fixture = ET.fromstring(archive.read('GeneralSceneDescription.xml')).find('.//Fixture')
            assert fixture.findtext('FixtureID') == '  F & 0  '
            assert fixture.findtext('FixtureIDNumeric') == '0'
            assert fixture.findtext('UnitNumber') == '0'

        result = run(cli, "scene", str(source), "--output", str(output),
                     "--command", "f 1", "--command", "pos x 1",
                     "--command", "pos y ++2")
        assert result.returncode == 0, result.stderr
        assert digest(source) == source_digest
        assert run(cli, "inspect", str(output), "--json").returncode in (0, 1)
        with zipfile.ZipFile(output) as archive:
            packaged_gdtfs = [name for name in archive.namelist()
                              if name.lower().endswith(".gdtf")]
            assert len(packaged_gdtfs) == 1
            assert archive.read(packaged_gdtfs[0])
            xml = archive.read("GeneralSceneDescription.xml").decode()
            assert "1000" in xml and "2000" in xml

        unchanged = output.read_bytes()
        assert run(cli, "scene", str(source), "--output", str(output),
                   "--command", "f 1").returncode != 0
        assert output.read_bytes() == unchanged
        failure = run(cli, "scene", str(source), "--output", str(output),
                      "--overwrite", "--command", "f 1 pos x 4 f - 1 pos y 2",
                      "--json")
        assert failure.returncode != 0
        failure_json = json.loads(failure.stdout)
        assert failure_json["success"] is False
        assert failure_json["scene_changed"] is True
        assert failure_json["output_published"] is False
        assert failure_json["command_results"][-1]["diagnostics"][0]["code"] == \
            "scene.transform.no_effective_targets"
        assert output.read_bytes() == unchanged
        human_failure = run(
            cli, "scene", str(source), "--output", str(root / "failed.mvr"),
            "--command", "pos x 1")
        assert human_failure.returncode != 0
        assert "scene.transform.no_effective_targets" in human_failure.stderr
        assert not (root / "failed.mvr").exists()
        assert digest(source) == source_digest
        assert run(cli, "scene", str(source), "--command", "f 1").returncode == 2
        assert run(cli, "scene", str(source), "--output", str(source),
                   "--overwrite", "--command", "f 1").returncode != 0
        assert digest(source) == source_digest

        source_alias = root / "source-alias.mvr"
        try:
            source_alias.symlink_to(source)
        except OSError:
            source_alias = None
        if source_alias is not None:
            assert run(cli, "scene", str(source), "--output", str(source_alias),
                       "--overwrite", "--command", "f 1").returncode != 0
            assert digest(source) == source_digest

        uppercase_source = root / "uppercase.MVR"
        uppercase_source.write_bytes(source.read_bytes())
        uppercase_output = root / "uppercase-output.mvr"
        uppercase_result = run(
            cli, "scene", str(uppercase_source), "--output",
            str(uppercase_output), "--command", "f 1")
        assert uppercase_result.returncode == 0, uppercase_result.stderr
        assert uppercase_source.read_bytes() == source.read_bytes()

        overwritten = run(cli, "scene", str(source), "--output", str(output),
                          "--overwrite", "--command", "f 1",
                          "--command", "rot z 90", "--json")
        assert overwritten.returncode == 0, overwritten.stderr
        overwritten_json = json.loads(overwritten.stdout)
        assert overwritten_json["scene_changed"] is True
        assert overwritten_json["output_published"] is True
        assert digest(source) == source_digest

        with zipfile.ZipFile(output) as archive:
            xml = ET.fromstring(archive.read("GeneralSceneDescription.xml"))
            matrix = xml.findtext(".//Fixture/Matrix")
            assert matrix
            columns = [tuple(map(float, column.split(",")))
                       for column in matrix.strip("{}").split("}{")]
            assert len(columns) == 4
            # A positive 90-degree yaw turns local X to world +Y and Y to -X.
            for actual, expected in zip(columns, [(0, 1, 0), (-1, 0, 0),
                                                   (0, 0, 1), (0, 0, 0)]):
                assert len(actual) == 3
                assert all(abs(a - b) < 1e-6 for a, b in zip(actual, expected))

        unsafe = root / "unsupported-standard-data.mvr"
        unsafe_xml = SCENE_XML.replace(
            "</Fixture>",
            '<Alignments><Alignment geometry="Beam" unsupported="invalid" up="0,0,1" '
            'direction="0,0,-1"/></Alignments></Fixture>')
        with zipfile.ZipFile(unsafe, "w") as archive:
            archive.writestr("GeneralSceneDescription.xml", unsafe_xml)
            archive.writestr("fixture.gdtf", fixture_bytes.getvalue())
        unsafe_digest = digest(unsafe)
        recovered = run(cli, "scene", str(unsafe), "--output", str(output),
                        "--overwrite", "--command", "clear", "--json")
        assert recovered.returncode == 0, recovered.stderr
        recovered_json = json.loads(recovered.stdout)
        assert recovered_json["output_published"] is True
        assert any("Alignments" in diagnostic and
                   "22222222-2222-4222-8222-222222222222" in diagnostic
                   for diagnostic in recovered_json["diagnostics"])
        assert digest(unsafe) == unsafe_digest
        with zipfile.ZipFile(output) as archive:
            xml = ET.fromstring(archive.read("GeneralSceneDescription.xml"))
            fixtures = xml.findall(".//Scene//Fixture")
            assert len(fixtures) == 1
            fixture = fixtures[0]
            assert fixture.attrib["uuid"] == "22222222-2222-4222-8222-222222222222"
            assert fixture.find("Alignments") is None
            assert fixture.findtext("GDTFMode") == "Mode"
            assert archive.read(fixture.findtext("GDTFSpec")) == fixture_bytes.getvalue()
            evidence = xml.findall(
                "./UserData/Data[@provider='org.perastage.canonical-recovery']/Finding")
            assert any("Alignments" in (finding.text or "") for finding in evidence)
        reopened = root / "reopened.mvr"
        assert run(cli, "scene", str(output), "--output", str(reopened),
                   "--command", "clear").returncode == 0
        human = run(cli, "scene", str(unsafe), "--output", str(reopened),
                    "--overwrite", "--command", "clear")
        assert human.returncode == 0
        assert "warning:" in human.stderr and "Alignments" in human.stderr
        assert digest(unsafe) == unsafe_digest
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
