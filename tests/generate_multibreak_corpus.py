"""Generate small original GDTF 1.2 and MVR 1.6 probes for manual console checks."""
import argparse
import copy
import io
from pathlib import Path
import uuid
import xml.etree.ElementTree as ET
import zipfile


def identity(name):
    return str(uuid.uuid5(uuid.NAMESPACE_URL, "https://perastage.org/tests/dmx/" + name))


def package(entries):
    data = io.BytesIO()
    with zipfile.ZipFile(data, "w") as archive:
        for name, value in entries.items():
            archive.writestr(zipfile.ZipInfo(name), value)
    return data.getvalue()


def profile(name, breaks):
    source = Path(__file__).resolve().parents[1] / "cmake/fixtures/Dummy1ch.description.xml"
    root = ET.parse(source).getroot()
    fixture = root.find("FixtureType")
    fixture.attrib.update(Name=name, ShortName=name, FixtureTypeID=identity(name))
    geometries = fixture.find("Geometries")
    body = geometries.find("Geometry")
    channels = fixture.find("DMXModes/DMXMode/DMXChannels")
    original = channels.find("DMXChannel")
    channels.remove(original)
    for index, number in enumerate(breaks):
        channel = copy.deepcopy(original)
        if number == "Overwrite":
            ref = ET.SubElement(body, "GeometryReference", Name="Instance", Geometry="Pixel")
            ET.SubElement(ref, "Break", DMXBreak="3", DMXOffset="5")
            ET.SubElement(geometries, "Geometry", Name="Pixel", Model="Body")
            channel.set("Geometry", "Pixel")
        elif index:
            part = ET.SubElement(body, "Geometry", Name=f"Part{index}")
            channel.set("Geometry", part.get("Name"))
        channel.set("DMXBreak", str(number))
        channels.append(channel)
    return package({"description.xml": ET.tostring(root, encoding="utf-8", xml_declaration=True)})


def generate(folder):
    folder.mkdir(parents=True, exist_ok=True)
    profiles = {"Single": [1], "Dual": [1, 2], "Sparse": [1, 8, 20], "Reference": [1, "Overwrite"]}
    resources = {name + ".gdtf": profile(name, breaks) for name, breaks in profiles.items()}
    for name, data in resources.items():
        (folder / name).write_bytes(data)
    cases = [
        ("Ordinary", "Single", [(None, "1")]),
        ("Multiple", "Dual", [(0, "1.21"), (1, "513")]),
        ("Missing primary", "Dual", [(1, "2.21")]),
        ("Missing secondary", "Dual", [(0, "41")]),
        ("Out of order", "Sparse", [(19, "3.41"), (0, "61"), (7, "2.61")]),
        ("Overwrite", "Reference", [(0, "81"), (2, "3.81")]),
        ("Missing definition", "Unavailable", [(7, "4.1")]),
    ]
    root = ET.Element("GeneralSceneDescription", verMajor="1", verMinor="6",
                      provider="Perastage", providerVersion="1")
    layers = ET.SubElement(ET.SubElement(root, "Scene"), "Layers")
    children = ET.SubElement(ET.SubElement(layers, "Layer", name="Breaks", uuid=identity("layer")), "ChildList")
    for index, (name, spec, assignments) in enumerate(cases, 1):
        fixture = ET.SubElement(children, "Fixture", name=name, uuid=identity("fixture/" + name))
        ET.SubElement(fixture, "Matrix").text = "{1,0,0}{0,1,0}{0,0,1}{" + str(index * 500) + ",0,1000}"
        for tag, value in [("GDTFSpec", spec + ".gdtf"), ("GDTFMode", "Default"),
                           ("FixtureID", str(index)), ("FixtureIDNumeric", str(index)), ("UnitNumber", str(index))]:
            ET.SubElement(fixture, tag).text = value
        addresses = ET.SubElement(fixture, "Addresses")
        for number, value in assignments:
            attributes = {} if number is None else {"break": str(number)}
            ET.SubElement(addresses, "Address", attributes).text = value
    # The published notation also admits dotted addresses. The pinned XSD
    # accepts integers only, so keep that compatibility probe separate.
    resources["GeneralSceneDescription.xml"] = ET.tostring(root, encoding="utf-8", xml_declaration=True)
    (folder / "Dotted.mvr").write_bytes(package(resources))
    for address in root.iter("Address"):
        if "." in address.text:
            universe, channel = map(int, address.text.split("."))
            address.text = str((universe - 1) * 512 + channel)
    resources["GeneralSceneDescription.xml"] = ET.tostring(root, encoding="utf-8", xml_declaration=True)
    (folder / "Breaks.mvr").write_bytes(package(resources))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    generate(parser.parse_args().directory)
