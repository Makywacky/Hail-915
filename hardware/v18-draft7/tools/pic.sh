kicad-cli pcb export svg $1 -l $2 -o /tmp/p$$.svg --page-size-mode 0 --exclude-drawing-sheet >/dev/null && /home/user/cq/bin/python - /tmp/p$$.svg $3 <<'P'
import cairosvg,sys,re
s=open(sys.argv[1]).read(); s=re.sub(r'width="[\d.]+mm" height="[\d.]+mm" viewBox="[^"]*"','width="66mm" height="102mm" viewBox="48 30 66 102"',s,1)
cairosvg.svg2png(bytestring=s.encode(),write_to=sys.argv[2],output_height=1900,background_color='white')
P
