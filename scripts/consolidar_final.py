#!/usr/bin/env python3
"""Execute da raiz: python scripts/consolidar_final.py (pandas, matplotlib)."""
from pathlib import Path
import argparse
import numpy as np
import pandas as pd
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

p=argparse.ArgumentParser();p.add_argument('--raiz',type=Path,default=Path('.'));p.add_argument('--complementar',type=Path);p.add_argument('--saida',type=Path);a=p.parse_args()
r=a.raiz; c=a.complementar or r/'resultados/complementar-2322031'; out=a.saida or r/'analise'; out.mkdir(parents=True,exist_ok=True)
figdir=out/'graficos';figdir.mkdir(exist_ok=True)
sc=['aleatorio','quase','inverso']; labels={'aleatorio':'Aleatório','quase':'Quase ordenado','inverso':'Inverso','openmp':'OpenMP-CPU','mpi-openmp':'MPI + OpenMP','openmp-gpu':'OpenMP-GPU','cuda':'CUDA'}
ns=[10**6,10**7,10**8]
o=pd.read_csv(c/'openmp.csv').assign(processos=1);o['threads_por_processo']=o.threads
m=pd.read_csv(c/'mpi.csv');g=pd.read_csv(r/'resultados/gpu-2320133.csv');q=pd.read_csv(r/'tempos_20261207_204524.csv');original=pd.read_csv(c/'resumo.csv')
for d,num,col,val in [(o,180,'correto','OK'),(m,360,'correto','OK'),(g,54,'valido',1),(q,81,'correto','OK')]:
    assert len(d)==num and d[col].eq(val).all()
keys=['versao','grade','cenario','n','processos','threads_por_processo']
x=pd.concat([o,m],ignore_index=True);x['merge_pct']=100*x.merge_s/x.tempo_segundos;x['comunicacao_pct']=100*(x.scatter_s+x.gather_s)/x.tempo_segundos
assert (x.threads==x.processos*x.threads_por_processo).all()
assert x.groupby(keys).repeticao.apply(lambda z:sorted(z)==[1,2,3]).all()
s=x.groupby(keys,as_index=False).agg(mediana_s=('tempo_segundos','median'),min_s=('tempo_segundos','min'),max_s=('tempo_segundos','max'),scatter_mediana_s=('scatter_s','median'),gather_mediana_s=('gather_s','median'),merge_mediana_s=('merge_s','median'),merge_pct=('merge_pct','median'),comunicacao_pct=('comunicacao_pct','median'))
s['trabalhadores']=s.processos*s.threads_por_processo
base=s.set_index(keys).mediana_s
s['referencia_s']=[base[(v,grade,cen,n if grade=='forte' else 10**6,1,1)] for v,grade,cen,n,_,_ in s[keys].itertuples(index=False,name=None)]
s['speedup_forte']=np.where(s.grade.eq('forte'),s.referencia_s/s.mediana_s,np.nan)
s['eficiencia']=s.referencia_s/s.mediana_s/np.where(s.grade.eq('forte'),s.trabalhadores,1)
z=s.merge(original,on=keys,suffixes=('_novo','_original'),validate='one_to_one');assert len(z)==180 and np.allclose(z.mediana_s_novo,z.mediana_s_original) and np.allclose(z.eficiencia_novo,z.eficiencia_original)
s.to_csv(out/'metricas_cpu.csv',index=False)
assert g.groupby(['versao','cenario','n']).repeticao.apply(lambda z:sorted(z)==[1,2,3]).all()
g['transferencia_pct']=100*(g.h2d_s+g.d2h_s)/g.total_s
gs=g.groupby(['versao','cenario','n'],as_index=False).agg(mediana_s=('total_s','median'),min_s=('total_s','min'),max_s=('total_s','max'),ordenacao_s=('ordenacao_s','median'),h2d_s=('h2d_s','median'),d2h_s=('d2h_s','median'),transferencia_pct=('transferencia_pct','median'))
f=s[s.grade.eq('forte')]; ref=f[(f.versao=='openmp')&(f.trabalhadores==1)].set_index(['cenario','n']).mediana_s
gs['aceleracao_cpu_1t']=[ref[(cen,n)]/t for cen,n,t in gs[['cenario','n','mediana_s']].itertuples(index=False,name=None)]
gs.to_csv(out/'metricas_gpu.csv',index=False)
qsum=q.groupby(['algoritmo','cenario','n'],as_index=False).agg(mediana_s=('tempo_segundos','median'),min_s=('tempo_segundos','min'),max_s=('tempo_segundos','max'));qsum.to_csv(out/'metricas_sequenciais.csv',index=False)
# Selecao da menor mediana observada, nao uma configuracao fixada a priori.
best=f.loc[f.groupby(['versao','cenario','n']).mediana_s.idxmin()].copy(); comp=pd.concat([best[['versao','cenario','n','mediana_s','processos','threads_por_processo','trabalhadores']],gs[['versao','cenario','n','mediana_s']]],ignore_index=True)
comp['aceleracao_cpu_1t']=[ref[(cen,n)]/t for cen,n,t in comp[['cenario','n','mediana_s']].itertuples(index=False,name=None)];comp.to_csv(out/'comparacao_geral.csv',index=False)
plt.rcParams.update({'font.size':10,'axes.spines.top':False,'axes.spines.right':False,'figure.dpi':140})
colors={'openmp':'#386a98','mpi-openmp':'#b36b2f','openmp-gpu':'#45856e','cuda':'#7959a6'}
def save(fig,name):
    fig.tight_layout();fig.savefig(figdir/(name+'.png'),bbox_inches='tight',dpi=180);plt.close(fig)
def panel(title,ylabel):
    fig,axs=plt.subplots(1,3,figsize=(12,4),sharey=True);fig.suptitle(title,fontsize=14,fontweight='bold');axs[0].set_ylabel(ylabel)
    for ax,cen in zip(axs,sc):ax.set_title(labels[cen]);ax.grid(axis='y',alpha=.25)
    return fig,axs
fig,axs=panel('Tempo mediano por volume de dados','Tempo (s) — escala log')
for ax,cen in zip(axs,sc):
    for v,d in comp[comp.cenario.eq(cen)].groupby('versao'):
        d=d.sort_values('n');ax.plot(d.n,d.mediana_s,'o-',label=labels[v],color=colors[v]);
    ax.set(xscale='log',yscale='log',xticks=ns,xticklabels=['1 M','10 M','100 M'],xlabel='Elementos')
axs[0].legend(fontsize=8);save(fig,'01_tempos')
fig,axs=panel('Escalabilidade forte — 100 milhões de elementos','Speedup interno')
for ax,cen in zip(axs,sc):
    d=f[(f.n==10**8)&(f.cenario==cen)]
    for v,dd in d.groupby('versao'):
        if v=='openmp':ax.plot(dd.trabalhadores,dd.speedup_forte,'o-',label=labels[v],color=colors[v])
        else:
            for t,dt in dd.groupby('threads_por_processo'):
                ax.plot(dt.trabalhadores,dt.speedup_forte,'o--',label=f'MPI × {t} threads',alpha=.85)
    ax.plot([1,32],[1,32],':',color='gray',label='Ideal');ax.set(xscale='log',xticks=[1,2,4,8,16,32],xticklabels=[1,2,4,8,16,32],xlabel='Trabalhadores')
axs[0].legend(fontsize=7);save(fig,'02_speedup_forte')
fig,axs=panel('Eficiência forte — 100 milhões de elementos','Eficiência (%)')
for ax,cen in zip(axs,sc):
    d=f[(f.n==10**8)&(f.cenario==cen)]
    for v,dd in d.groupby('versao'):
        if v=='openmp':ax.plot(dd.trabalhadores,100*dd.eficiencia,'o-',label=labels[v],color=colors[v])
        else:
            for t,dt in dd.groupby('threads_por_processo'):ax.plot(dt.trabalhadores,100*dt.eficiencia,'o--',label=f'MPI × {t} threads')
    ax.axhline(100,ls=':',color='gray');ax.set(xscale='log',xticks=[1,2,4,8,16,32],xticklabels=[1,2,4,8,16,32],xlabel='Trabalhadores')
axs[0].legend(fontsize=7);save(fig,'03_eficiencia_forte')
fig,axs=panel('Escalabilidade fraca — 1 milhão de elementos por trabalhador','Eficiência fraca (%)')
for ax,cen in zip(axs,sc):
    for v,d in s[(s.grade=='fraca')&(s.cenario==cen)].groupby('versao'):
        d=d.sort_values('trabalhadores');ax.plot(d.trabalhadores,100*d.eficiencia,'o-',label=labels[v],color=colors[v])
    ax.axhline(100,ls=':',color='gray');ax.set(xscale='log',xticks=[1,2,4,8,16],xticklabels=[1,2,4,8,16],xlabel='Trabalhadores',ylim=(0,110))
axs[0].legend(fontsize=8);save(fig,'04_escala_fraca')
fig,axs=panel('Transferência CPU–GPU — participação no tempo total','Transferência (%)')
for ax,cen in zip(axs,sc):
    for v,d in gs[gs.cenario.eq(cen)].groupby('versao'):
        d=d.sort_values('n');ax.plot(d.n,d.transferencia_pct,'o-',label=labels[v],color=colors[v])
    ax.set(xscale='log',xticks=ns,xticklabels=['1 M','10 M','100 M'],xlabel='Elementos',ylim=(0,100))
axs[0].legend(fontsize=8);save(fig,'05_transferencias_gpu')
fig,axs=panel('MPI — comunicação e merge global, 100 milhões','Parcela mediana do tempo (%)')
for ax,cen in zip(axs,sc):
    d=f[(f.versao=='mpi-openmp')&(f.cenario==cen)&(f.n==10**8)&(f.threads_por_processo==4)].sort_values('processos')
    ax.plot(d.processos,d.comunicacao_pct,'o-',label='Scatter + gather');ax.plot(d.processos,d.merge_pct,'s-',label='Merge global no root');ax.set(xticks=[1,2,4,8],xlabel='Processos (4 threads cada)',ylim=(0,100))
axs[0].legend(fontsize=8);save(fig,'06_overhead_mpi')
fig,axs=panel('Algoritmos sequenciais — faixa de tamanhos própria','Tempo (s) — escala log')
for ax,cen in zip(axs,sc):
    for v,d in qsum[qsum.cenario.eq(cen)].groupby('algoritmo'):
        ax.plot(d.n,d.mediana_s,'o-',label=v.capitalize())
    ax.set(xscale='log',yscale='log',xticks=[1000,5000,10000],xticklabels=['1 mil','5 mil','10 mil'],xlabel='Elementos')
axs[0].legend(fontsize=8);save(fig,'07_sequencial')
print('Validação: 594 execuções paralelas, 81 sequenciais; 180 grupos CPU conferidos; 7 gráficos gerados.')
