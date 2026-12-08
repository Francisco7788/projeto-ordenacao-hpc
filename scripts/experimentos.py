#!/usr/bin/env python3
"""Executa somente GPU; resultados CPU/MPI são integrados posteriormente."""
import argparse
import csv
import os
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
FIELDS = 'versao,n,cenario,seed,p,total_s,ordenacao_s,h2d_s,d2h_s,merge_mpi_s,valido,repeticao'.split(',')

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--n', type=int, nargs='+', default=[10**6,10**7,10**8])
    p.add_argument('--repeticoes', type=int, default=3)
    p.add_argument('--versoes', nargs='+', choices=['openmp-gpu','cuda'], default=['openmp-gpu','cuda'])
    p.add_argument('--seed', type=int, default=42)
    p.add_argument('--timeout', type=int, default=1800, help='limite em segundos por execução')
    p.add_argument('--saida', type=pathlib.Path, required=True)
    a = p.parse_args()
    if min(a.n)<1 or a.repeticoes<1 or a.timeout<1 or not 0<=a.seed<=2**32-1: p.error('Parâmetros inválidos')
    if len(set(a.versoes))!=len(a.versoes) or len(set(a.n))!=len(a.n): p.error('Valores duplicados')
    a.saida.parent.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, OMP_TARGET_OFFLOAD='MANDATORY'); env.pop('HPC_ALLOW_HOST',None)
    falhas = 0
    # x impede sobrescrever uma coleta existente. Resultados parciais são preservados.
    with a.saida.open('x', newline='') as f, pathlib.Path(str(a.saida)+'.falhas.log').open('w') as log:
        w=csv.writer(f); w.writerow(FIELDS); f.flush()
        for n in a.n:
            for cenario in ['aleatorio','quase','inverso']:
                for r in range(1,a.repeticoes+1):
                    # Alterna a ordem das versões entre repetições.
                    for versao in (a.versoes if r%2 else a.versoes[::-1]):
                        cmd=[str(ROOT/'gpu'/versao/'ordenacao'),str(n),cenario,str(a.seed)]
                        try:
                            proc=subprocess.run(cmd,env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,universal_newlines=True,timeout=a.timeout)
                            row=next(csv.reader([proc.stdout.strip()]))
                            if (proc.returncode!=0 or len(row)!=11 or row[:5]!=[versao,str(n),cenario,str(a.seed),'1'] or row[-1]!='1'):
                                raise ValueError('retorno {}: {} {}'.format(proc.returncode,proc.stdout,proc.stderr))
                            w.writerow(row+[r]); f.flush()
                            print('{} N={} {} rep={} OK'.format(versao,n,cenario,r),flush=True)
                        except (OSError,ValueError,subprocess.TimeoutExpired) as e:
                            falhas+=1; log.write('{} N={} {} rep={}: {}\n'.format(versao,n,cenario,r,e)); log.flush()
                            print('Falha: {}'.format(cmd),file=sys.stderr)
    return 1 if falhas else 0

if __name__=='__main__': sys.exit(main())
