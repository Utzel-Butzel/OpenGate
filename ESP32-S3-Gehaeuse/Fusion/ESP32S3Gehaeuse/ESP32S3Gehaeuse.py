"""Erzeugt ein neues Fusion-Dokument mit zwei Körpern und editierbarer Zeitleiste."""
import math
import importlib.util
from pathlib import Path
import traceback
import adsk.core as core
import adsk.fusion as fusion
def konstruktion():
    datei = Path(__file__).resolve().with_name('geometrie.py')
    spec = importlib.util.spec_from_file_location('esp32_geometrie', datei)
    modul = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(modul)
    return modul


def punkt(x, y):
    return core.Point3D.create(x / 10, y / 10, 0)


def kontur(skizze, form):
    kurven = skizze.sketchCurves
    if form[0] == 'circle':
        _, x, y, radius = form
        kurven.sketchCircles.addByCenterRadius(punkt(x, y), radius / 10)
        return
    _, l, r, u, o, rad = form
    if rad == 0:
        kurven.sketchLines.addTwoPointRectangle(punkt(l, u), punkt(r, o))
        return
    def linie(x, y, xx, yy):
        kurven.sketchLines.addByTwoPoints(punkt(x, y), punkt(xx, yy))
    def bogen(cx, cy, x, y):
        kurven.sketchArcs.addByCenterStartSweep(punkt(cx,cy), punkt(x,y), math.pi/2)
    linie(l+rad,u,r-rad,u)
    bogen(r-rad,u+rad,r-rad,u)
    linie(r,u+rad,r,o-rad)
    bogen(r-rad,o-rad,r,o-rad)
    linie(r-rad,o,l+rad,o)
    bogen(l+rad,o-rad,l+rad,o)
    linie(l,o-rad,l,u+rad)
    bogen(l+rad,u+rad,l,u+rad)


def wert(mm):
    return core.ValueInput.createByString(f'{mm:.6f} mm')


def usb_fenster(skizze, form):
    _, y, z, breite, hoehe = form
    def in_skizze(y_mm, z_mm):
        return skizze.modelToSketchSpace(core.Point3D.create(0, y_mm/10, z_mm/10))
    mitte = in_skizze(y, z)
    entlang = in_skizze(y+1, z)
    anker = skizze.sketchPoints.add(mitte)
    # Die Maße der beiden Mittelpunkte folgen denselben Benutzerparametern.
    orient = fusion.DimensionOrientations
    for axis, richtung in [('x',orient.HorizontalDimensionOrientation), ('y',orient.VerticalDimensionOrientation)]:
        textpos = core.Point3D.create(mitte.x*1.35, mitte.y*1.35, 0)
        mass = skizze.sketchDimensions.addDistanceDimension(skizze.originPoint, anker, richtung, textpos)
        ist_querachse = abs(getattr(entlang,axis)-getattr(mitte,axis)) > 0.05
        mass.parameter.expression = 'USB_Abstand / 2' if ist_querachse else 'USB_Mittenhoehe'
    skizze.addCenterPointSlot(anker, entlang, core.ValueInput.createByString('USB_Hoehe'),
                              True, core.ValueInput.createByString('(USB_Breite - USB_Hoehe) / 2'))
    dimensionen = skizze.sketchDimensions
    dimensionen.item(dimensionen.count-2).parameter.expression = 'USB_Hoehe'
    dimensionen.item(dimensionen.count-1).parameter.expression = '(USB_Breite - USB_Hoehe) / 2'



def bauteil(root, name, schritte):
    body = None
    op = fusion.FeatureOperations
    operationen = {'new':op.NewBodyFeatureOperation, 'cut':op.CutFeatureOperation,
                   'join':op.JoinFeatureOperation}
    for titel, modus, z0, z1, formen in schritte:
        front = formen[0][0] == 'front_slot'
        sketch = root.sketches.add(root.yZConstructionPlane if front else root.xYConstructionPlane)
        sketch.name = titel + ' – Kontur'
        sketch.isComputeDeferred = True
        for form in formen:
            if front:
                usb_fenster(sketch, form)
            else:
                kontur(sketch, form)
        sketch.isComputeDeferred = False
        profile = core.ObjectCollection.create()
        for p in sketch.profiles:
            profile.add(p)
        if profile.count != len(formen):
            raise RuntimeError(f'{titel}: {profile.count} geschlossene Profile gefunden')
        extr = root.features.extrudeFeatures
        eingabe = extr.createInput(profile, operationen[modus])
        eingabe.startExtent = fusion.OffsetStartDefinition.create(wert(z0))
        eingabe.setOneSideExtent(fusion.DistanceExtentDefinition.create(wert(z1-z0)),
                                 fusion.ExtentDirections.PositiveExtentDirection)
        if modus == 'cut':
            eingabe.participantBodies = [body]
        feature = extr.add(eingabe)
        feature.name = titel
        if modus == 'new':
            body = feature.bodies.item(0)
            body.name = name
        sketch.isLightBulbOn = False
    return body


def run(context):
    app = core.Application.get()
    try:
        app.documents.add(core.DocumentTypes.FusionDesignDocumentType)
        design = fusion.Design.cast(app.activeProduct)
        design.designType = fusion.DesignTypes.ParametricDesignType
        masse = konstruktion()
        for name, mm, hinweis in [('USB_Breite',masse.USB_BREITE,'Gesamtbreite je Stirnfenster'),
                                  ('USB_Hoehe',masse.USB_HOEHE,'Höhe der gerundeten Stirnfenster'),
                                  ('USB_Abstand',masse.USB_ABSTAND,'Abstand der USB-C-Buchsenmitten'),
                                  ('USB_Mittenhoehe',masse.USB_MITTE_Z,'Höhe der Buchsenmitte über der Unterseite')]:
            design.userParameters.add(name,wert(mm),'mm',hinweis)
        shell, lid = masse.konstruktion()
        base = bauteil(design.rootComponent, 'Unterschale', shell)
        cover = bauteil(design.rootComponent, 'Acryldeckel', lid)
        # Verwende die lokal installierte Darstellungsbibliothek, falls vorhanden.
        try:
            lib = app.materialLibraries.itemById('BA5EE55E-9982-449B-9D66-9F036540E140')
            if lib:
                for name, body in [('Plastic - Matte (Black)',base),('Acrylic (Clear)',cover)]:
                    appearance = lib.appearances.itemByName(name)
                    if appearance:
                        body.appearance = appearance
        except RuntimeError:
            pass
        if not design.computeAll() or design.rootComponent.bRepBodies.count != 2:
            raise RuntimeError('Neuberechnung oder Körperprüfung fehlgeschlagen.')
        app.activeViewport.fit()
        out = Path(__file__).resolve().parents[2]
        ziel = out/'ESP32-S3-Gehaeuse.f3d'
        nummer = 2
        while ziel.exists():
            ziel = out/f'ESP32-S3-Gehaeuse-{nummer}.f3d'
            nummer += 1
        options = design.exportManager.createFusionArchiveExportOptions(str(ziel))
        if not design.exportManager.execute(options):
            raise RuntimeError('Das Fusion-Archiv konnte nicht geschrieben werden.')
    except Exception:
        app.userInterface.messageBox(traceback.format_exc(), 'ESP32-S3-Gehäuse')
