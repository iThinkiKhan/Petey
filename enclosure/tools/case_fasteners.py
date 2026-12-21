"""Check the four existing heat-set insert seats and rear-entering M2 screws."""
def checks(pc,front,rear):
    results=[]
    def check(name,ok):results.append((name,bool(ok)))
    seat_z=pc.PLATE_BACK
    head_seat=pc.BACK_Z+pc.M2_HEAD_DEPTH
    tip=head_seat+16.0
    check('M2x16 reaches through full 3 mm insert',tip>=seat_z+3.0)
    for i,(x,y) in enumerate(pc.FRAME_SCREWS,1):
        pilot=pc.cyl_z(x,y,1.4,seat_z+.01,seat_z+3.99)
        entry=pc.cyl_z(x,y,1.4,seat_z-.02,seat_z+.02)
        # Full 0.9 mm radial wall around a 3 mm OD insert, above entry chamfer.
        wall=pc.cyl_z(x,y,2.4,seat_z+.4,seat_z+3)-pc.cyl_z(x,y,1.5,seat_z+.39,seat_z+3.01)
        passage=pc.cyl_z(x,y,1.3,head_seat+.01,seat_z+.01)
        head=pc.cyl_z(x,y,2.25,pc.BACK_Z+.01,head_seat-.01)
        screw=pc.cyl_z(x,y,1.0,head_seat,tip)
        tip_air=pc.cyl_z(x,y,1.0,tip,tip+.5)
        prefix=f'case fastener {i}: '
        check(prefix+'2.8 mm pilot open 4 mm deep',pc.vol(front&pilot)<.001)
        check(prefix+'insert entry accessible from mating face',pc.vol(front&entry)<.001)
        check(prefix+'at least 0.9 mm wall around 3 mm insert',pc.vol(wall-front)<.001)
        check(prefix+'2.6 mm rear clearance passage',pc.vol(rear&passage)<.001)
        check(prefix+'4.5 mm rear head recess',pc.vol(rear&head)<.001)
        check(prefix+'M2x16 clears both printed parts',pc.vol(front&screw)<.001 and pc.vol(rear&screw)<.001)
        check(prefix+'at least 0.5 mm screw-tip clearance',pc.vol(front&tip_air)<.001)
    return results
