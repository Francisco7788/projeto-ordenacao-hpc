#!/usr/bin/env python3
"""Agrega medições reais, sem preencher dados ausentes."""
import argparse
import collections
import csv
import math
import pathlib
import statistics

TIMES=['total_s','ordenacao_s','h2d_s','d2h_s','merge_mpi_s']

def ratio(a,b):
    return a/b if a is not None and b is not None and b>0 else None

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('csvs',nargs='+',type=pathlib.Path)
    p.add_argument('--baseline',default='insertion',help='nome exato da versão sequencial de referência')
    p.add_argument('--saida',required=True,type=pathlib.Path)
    a=p.parse_args(); groups=collections.defaultdict(list); seen=set()
    for path in a.csvs:
        with path.open(newline='') as f:
            for row in csv.DictReader(f):
                if row['valido']!='1' or row['versao']=='openmp-host-test': continue
                key=(row['versao'],int(row['n']),row['cenario'],int(row['seed']),int(row['p']))
                ident=key+(int(row['repeticao']),)
                if ident in seen: raise ValueError('Medição duplicada: '+str(ident))
                seen.add(ident)
                values={t:float(row[t]) if row.get(t) else None for t in TIMES}
                if values['total_s'] is None or values['total_s']<=0 or any(v is not None and (v<0 or not math.isfinite(v)) for v in values.values()): raise ValueError('Tempo inválido: '+str(ident))
                if key[1]<1 or key[4]<1: raise ValueError('N/p inválido')
                groups[key].append(values)
    med={}
    for key,rows in groups.items():
        med[key]={t:statistics.median([r[t] for r in rows]) if all(r[t] is not None for r in rows) else None for t in TIMES}
    fields=['versao','n','cenario','seed','p','repeticoes','total_mediana_s','total_min_s','total_max_s','ordenacao_mediana_s','h2d_mediana_s','d2h_mediana_s','merge_mpi_mediana_s','transferencia_pct','merge_mpi_pct','speedup_baseline','eficiencia_baseline_cpu','speedup_forte','eficiencia_forte','eficiencia_fraca']
    a.saida.parent.mkdir(parents=True,exist_ok=True)
    with a.saida.open('x',newline='') as f:
        w=csv.writer(f); w.writerow(fields)
        for key,m in sorted(med.items()):
            versao,n,c,seed,rec=key; total=m['total_s']; times=[r['total_s'] for r in groups[key]]
            gpu=versao in ('cuda','openmp-gpu')
            ref=med.get((a.baseline,n,c,seed,1),{}).get('total_s')
            sb=ratio(ref,total)
            forte=None if gpu else ratio(med.get((versao,n,c,seed,1),{}).get('total_s'),total)
            fraca=None if gpu or n%rec else ratio(med.get((versao,n//rec,c,seed,1),{}).get('total_s'),total)
            transfer=100*(m['h2d_s']+m['d2h_s'])/total if m['h2d_s'] is not None and m['d2h_s'] is not None else None
            merge=100*m['merge_mpi_s']/total if m['merge_mpi_s'] is not None else None
            w.writerow(list(key)+[len(times),total,min(times),max(times),m['ordenacao_s'],m['h2d_s'],m['d2h_s'],m['merge_mpi_s'],transfer,merge,sb,None if gpu or sb is None else sb/rec,forte,None if forte is None else forte/rec,fraca])
    print('Grupos válidos:',len(med))

if __name__=='__main__': main()
