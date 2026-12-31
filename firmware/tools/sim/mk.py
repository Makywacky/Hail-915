import sys
src=open(sys.argv[1]).read(); i=src.index('int main(int argc')
line=[l for l in src.split('\n') if 'puts("standby and waking")' in l][0:1]
s=src.index('  puts("standby and waking")'); e=src.index('  puts("texts sent twice')
print(src[:i].replace('../hail915/src',sys.argv[2]+'/hail915/src')+'int main(int argc,char**argv){ if(argc>1)seed_=atoi(argv[1]);\n'+src[s:e]+' return 0;}')
