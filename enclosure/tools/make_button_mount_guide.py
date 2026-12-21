"""Illustrated assembly instructions using the exported-solid renders."""
from pathlib import Path
import json
from reportlab.platypus import SimpleDocTemplate,Paragraph,Spacer,Image,PageBreak,Table,TableStyle
from reportlab.lib.styles import getSampleStyleSheet,ParagraphStyle
from reportlab.lib.units import mm
from reportlab.lib.colors import HexColor,white
from PIL import Image as PILImage
from pypdf import PdfReader
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'out/daily_v10/Petey_P4_Button_Mount_20261125'
PDF=OUT/'Button_Mount_Assembly.pdf'
assert json.loads((OUT/'validation/button_mount_checks.json').read_text())['passed']
styles=getSampleStyleSheet()
styles.add(ParagraphStyle(name='MainTitle',fontName='Helvetica-Bold',fontSize=17,leading=21,textColor=HexColor('#263e4d'),spaceAfter=7))
styles.add(ParagraphStyle(name='BodySmall',fontName='Helvetica',fontSize=9.5,leading=12.5,spaceAfter=6))
styles.add(ParagraphStyle(name='StepText',fontName='Helvetica',fontSize=9.5,leading=12.5,spaceAfter=7))
def para(t,style='BodySmall'):return Paragraph(t,styles[style])
def picture(name,width):
    size=PILImage.open(OUT/'pictures'/name).size
    return Image(str(OUT/'pictures'/name),width=width*mm,height=width*mm*size[1]/size[0])
def footer(c,doc):
    c.saveState();c.setFont('Helvetica',8);c.setFillColor(HexColor('#7a858c'))
    c.drawString(18*mm,10*mm,'Petey P4 V10 / 25 Nov 2026 / geometry only - Jim slices')
    c.drawRightString(198*mm,10*mm,str(doc.page));c.restoreState()
story=[para('Buttons that can be loaded and serviced','MainTitle'),
       para('<b>Matched V10 set:</b> 1 new front frame, 1 keeper and 3 new buttons. Reuse the rear, stand and plaque. Try the small 5 mm-wall sample on page 2 before the full frame.'),
       picture('Assembly_Exploded.png',178),Spacer(1,3*mm)]
steps=[
('Transfer the display/PCB as one module.','Use the board standoffs and original mounting screws. Preserve the natural ribbon bend; support the module and keep pressure off the glass.'),
('Load buttons from the OPEN REAR.','Long stem points outside; the flat printed face points toward the keeper. Lower each collar into its open wall channel. The contact tip points toward its PCB switch. The assembly path clears the installed module in CAD; do not squeeze the collar through a round hole.'),
('Seat the green keeper from the same side.','Pads sit below the collars; its two shoulders seat against the front frame. Its flat rear face must be flush with the mating plane. Hold it there while fitting the rear cover.'),
('Check motion and close the case.','Use light pressure: all three keys must move freely and click their switches before the collar stop. If one binds or does not click, stop; do not force it. Keep wires away from the moving parts. Close the rear using the existing four case screws; it captures the keeper.'),
('Retain the correct mating rim.','If your reused rear still has the four old positioning tongues, trim only those flush. Keep the main rim and screw posts. No glue or additional fasteners are needed.')]
for i,(title,body) in enumerate(steps,1):story.append(para(f'<b>{i}. {title}</b> {body}','StepText'))
story.extend([PageBreak(),para('First print: the exact 5 mm wall sample','MainTitle'),
              para('Print <b>Fit_Check/01_wall_5mm.stl</b>, <b>Fit_Check/02_keeper_sample.stl</b>, and <b>ONE</b> copy of the production button. All are supplied in their print orientation; import geometry only and use your saved safe presets.'),
              picture('Fit_Sample.png',132),Spacer(1,3*mm)])
for t in [
    '<b>Load and remove:</b> insert the button from the rear, then the sample keeper. Hold the keeper flush by hand. The collar must enter freely, and the button must slide without rubbing. Remove the keeper and withdraw the button by reversing the loading direction.',
    '<b>No return spring in the sample:</b> it has no electronic switch. Move the button in and out manually. This checks printed assembly and sliding fit, not click force or electrical actuation.',
    '<b>Then use the complete matched set:</b> print the new front, full keeper and three V10 buttons. Old short keys and earlier long-key candidates are not the V10 design.']:
    story.append(para(t))
data=[['CAD allowance for measured 5 mm rim','Result'],['Outward stem from collar','4.5 mm'],['Nominal exposed length / after modeled 0.65 mm press','1.5 mm / 0.85 mm'],['Nominal air gap at PCB switch','0.25 mm']]
table=Table(data,colWidths=[137*mm,41*mm]);table.setStyle(TableStyle([
    ('BACKGROUND',(0,0),(-1,0),HexColor('#263e4d')),('TEXTCOLOR',(0,0),(-1,0),white),
    ('FONTNAME',(0,0),(-1,0),'Helvetica-Bold'),('FONTNAME',(0,1),(-1,-1),'Helvetica'),
    ('FONTSIZE',(0,0),(-1,-1),9),('BOTTOMPADDING',(0,0),(-1,-1),5),('TOPPADDING',(0,0),(-1,-1),5),
    ('GRID',(0,0),(-1,-1),.4,HexColor('#d8dfe3'))]));story.extend([table,Spacer(1,3*mm),
    para('<b>Limits:</b> complete swept loading/removal paths, stops and clearances pass CAD checks. These parts have not been physically printed. Actual switch stroke and click force remain unmeasured; verify a gentle click in the real module. Diagrams are explanatory, not cutting templates.')])
doc=SimpleDocTemplate(str(PDF),pagesize=(215.9*mm,279.4*mm),leftMargin=18*mm,rightMargin=18*mm,
                      topMargin=15*mm,bottomMargin=17*mm,title='Petey P4 V10 - rear-loaded button assembly')
doc.build(story,onFirstPage=footer,onLaterPages=footer)
r=PdfReader(str(PDF));assert len(r.pages)==2,len(r.pages)
assert all('Petey P4 V10' in p.extract_text() for p in r.pages)
(OUT/'validation/assembly_pdf_checks.json').write_text(json.dumps({'passed':True,'pages':2,'page_size':'US Letter','diagrams':'Actual exported solids; explanatory scale'},indent=2))
print(PDF)
