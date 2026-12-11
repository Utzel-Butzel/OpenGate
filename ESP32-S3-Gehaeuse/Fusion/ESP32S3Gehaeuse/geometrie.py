"""Gemeinsame Maßdefinition in mm. X beginnt an der USB-seitigen Platinenkante."""
PCB_L = 57.0
PCB_W = 28.2
ANTENNE = 6.6
REIHEN = 25.4
RASTER = 2.54
PINZAHL = 22
ACRYL = 2.0
BODEN = 1.6
PLATINENAUFLAGE = 2.8
DECKELSITZ = 9.05
USB_BREITE = 10.8
USB_HOEHE = 4.9
USB_ABSTAND = 12.1
USB_MITTE_Z = 6.0

def rechteck(x0, x1, y0, y1, radius=0):
    return ('rect', x0, x1, y0, y1, radius)

def kreis(x, y, radius):
    return ('circle', x, y, radius)

def konstruktion():
    hinten = PCB_L + ANTENNE
    a, b = -2.5, hinten + 3.0
    w = PCB_W / 2
    rim = w + 3.6
    sitz = DECKELSITZ
    top = sitz + ACRYL + 0.45
    # Der Falz umschließt den Deckel mit 0,25 mm Spiel je Seite.
    aussen = rechteck(a, b, -rim, rim, 3.2)
    falz = rechteck(a+1.05, b-1.05, -rim+1.05, rim-1.05, 2.15)
    deckel = rechteck(a+1.30, b-1.30, -rim+1.30, rim-1.30, 1.90)
    schale = [('Grundkörper', 'new', 0, top, [aussen]),
              ('Innenraum', 'cut', BODEN, top+1, [rechteck(-0.4, hinten+0.65, -w-1.2, w+1.2, 0.75)]),
              ('Deckelfalz', 'cut', sitz, top+1, [falz])]
    def paar(x0, x1, y0, y1, r=0):
        return [rechteck(x0,x1,y0,y1,r), rechteck(x0,x1,-y1,-y0,r)]
    slots = paar(-0.25, PCB_L+0.25, REIHEN/2-2.15, REIHEN/2+2.15, 0.55)
    schale.append(('Durchbrüche für beide Stiftleisten','cut',-1,BODEN+0.15,slots))
    fenster = [('front_slot', seite * USB_ABSTAND / 2, USB_MITTE_Z, USB_BREITE, USB_HOEHE)
               for seite in (-1, 1)]
    for name, kontur in zip(('USB-C rechts', 'USB-C links'), fenster):
        schale.append((name, 'cut', a-0.2, 0.3, [kontur]))
    schale.append(('Rücksprung für Steckerkragen', 'cut', 2.4, 9.5,
                   [rechteck(a-0.2, -1.5, -13.2, 13.2)]))
    pads = []
    guides = []
    for x in (8, PCB_L-10):
        pads += paar(x,x+3.0,REIHEN/2-4.1,REIHEN/2-2.25,0.28)
        guides += paar(x,x+3.0,w+0.30,w+1.55,0.16)
    schale += [('Vier Platinenauflagen','join',BODEN-0.1,PLATINENAUFLAGE,pads),
               ('Seitliche Platinenführungen','join',BODEN-0.1,PLATINENAUFLAGE+2.0,guides),
               ('Anschläge neben der Antenne','join',BODEN-0.1,PLATINENAUFLAGE+1.8,paar(PCB_L+0.35,PCB_L+2.15,10.0,14.55,0.35))]
    schrauben = [(hinten-1.7, y) for y in (-w+1.45,w-1.45)]
    schale += [('Schraubdome','join',BODEN-0.15,sitz,[kreis(x,y,2.85) for x,y in schrauben]),
               ('Kernlöcher für 2-mm-Kunststoffschrauben','cut',sitz-5.0,sitz+0.2,[kreis(x,y,0.82) for x,y in schrauben]),
               ('Vordere Deckelhalter','join',sitz+ACRYL+0.25,sitz+ACRYL+1.10,paar(-0.3,3.8,w+0.85,rim-0.1,0.5))]
    taster=[(27.7,-5.3),(33.1,-5.3)]
    glas=[('Acrylzuschnitt','new',sitz,sitz+ACRYL,[deckel]),
          ('Schraubendurchführungen','cut',sitz-0.1,sitz+ACRYL+0.1,[kreis(x,y,1.20) for x,y in schrauben]),
          ('Zugang für BOOT und RST','cut',sitz-0.1,sitz+ACRYL+0.1,[kreis(x,y,1.8) for x,y in taster])]
    return schale, glas
