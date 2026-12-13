import { render, screen, within } from '@testing-library/react';
import { MemoryRouter } from 'react-router-dom';
import { describe, expect, it } from 'vitest';
import { MethodologyScreen } from './MethodologyScreen';

/** La pantalla enlaza con `Link` (React Router), así que necesita un enrutador. */
const renderScreen = () =>
  render(
    <MemoryRouter>
      <MethodologyScreen />
    </MemoryRouter>,
  );

/** Texto de la fila `label` de la sección de ciclo de vida. */
function row(label: string): string {
  const term = screen.getByText(label, { selector: 'dt' });
  return term.nextElementSibling?.textContent ?? '';
}

describe('MethodologyScreen', () => {
  it('describe el envejecimiento exacto de bono y cap/floor', () => {
    renderScreen();
    const text = row('Bono y cap/floor envejecidos');
    expect(text).toContain('envejecido día a día');
    expect(text).toContain('se liquidan');
    expect(text).toContain('el caplet ya fijado no entra en el valor');
    expect(text).not.toContain('periodos enteros restantes');
    expect(text).not.toContain('corte 3');
  });

  it('explica la regla de fines de semana y que un inhábil del índice no es faltante', () => {
    renderScreen();
    expect(row('Fines de semana')).toContain('la del viernes devenga también sábado y domingo (3 días)');
    expect(row('Fines de semana')).toContain('no avisan');
    expect(row('Fijación faltante')).toContain('Un día inhábil de su índice no es faltante');
    expect(row('Fijación faltante')).toContain('lunes a viernes');
  });

  it('no conserva frases de "hasta el corte 3" ni "sin calendario de inhábiles"', () => {
    const { container } = renderScreen();
    const text = container.textContent ?? '';
    expect(text).not.toContain('hasta el corte 3');
    expect(text).not.toContain('sin calendario de inhábiles');
  });

  it('la cascada del P&L explicado nombra el paso de los puntos forward y la base de MXN-USD', () => {
    renderScreen();
    expect(row('Orden de la cascada')).toContain('puntos forward y la base que calibran la curva MXN-USD');
  });

  it('la cascada convierte los flujos en dólares liquidados al spot de origen y manda la diferencia a Tipo de cambio', () => {
    renderScreen();
    const text = row('Orden de la cascada');
    expect(text).toContain('Los flujos en dólares liquidados en la ventana se convierten, en el primer paso, al tipo de cambio del snapshot de origen');
    expect(text).toContain('FIX de la fecha del flujo o, a falta de él, el spot final');
    expect(text).toContain('va al paso de tipo de cambio');
  });

  it('usa los mismos rótulos de producto que Pricers', () => {
    const { container } = renderScreen();
    const titles = [...container.querySelectorAll('h3, h2')].map((h) => h.textContent);
    for (const t of ['Forward FX', 'Opción FX', 'Cap / Floor', 'Opción sobre acción']) expect(titles).toContain(t);
  });

  it('describe la sección de colateral y curvas MXN con sus conceptos', () => {
    renderScreen();
    expect(document.getElementById('meth-csa')).not.toBeNull();
    expect(row('Curva MXN-USD')).toContain('Sin cotizaciones no existe');
    expect(row('Efecto del colateral')).toContain('MXN-USD');
    expect(row('Cross currency swap')).toContain('Nocional constante');
    expect(row('Calendarios')).toContain('no se ajustan por inhábil');
    expect(row('Calendarios')).toContain('salvo el 1 de enero y el Día de los Veteranos'); // H19
  });

  it('declara las limitaciones que dejó la auditoría del corte 3', () => {
    renderScreen();
    // R2: la paridad con TIIE-F es exacta solo con los días de cotización en los pilares de TIIE-F.
    expect(row('Curva MXN-USD')).toContain('solo si los días de cotización coinciden con los pilares de TIIE-F');
    expect(row('Curva MXN-USD')).toContain('No tiene pilar a un día');
    // D7: el forward FX bajo colateral USD casi no reacciona a SOFR.
    expect(row('Efecto del colateral')).toContain('apenas reacciona a un choque de SOFR');
    // D1: el intercambio inicial se liquida al salir del PV (en Estados no se promete que no haya pago inicial).
    expect(row('Cross currency swap')).toContain('se liquida en el P&L');
    expect(row('Estados')).toContain('salvo el intercambio inicial del cross currency swap');
    // D5/D6: cupón corrido a medio día y caplet fijado sin liquidación.
    expect(row('Bono y cap/floor envejecidos')).toContain('medio día');
    expect(row('Bono y cap/floor envejecidos')).toContain('su pago conocido deja de contar');
    // D2: la suma por plazo contra el paralelo, en términos relativos, en portafolios casi neutros.
    expect(row('DV01 por plazo')).toContain('casi neutro');
  });

  it('limita el devengo ACT/360 a swaps y opciones de tasa y describe el cupón del bono (H13)', () => {
    renderScreen();
    expect(row('Convención de días')).toContain('rigen para los swaps (también el cross currency swap) y las opciones de tasa');
    expect(row('Convención de días')).toContain('el bono no devenga ACT/360');
    expect(row('Cupón')).toContain('Nominal × tasa / frecuencia');
    expect(row('Cupón')).toContain('corre lineal');
  });

  it('dice que un swap sin tasa fija nace a la par', () => {
    renderScreen();
    expect(row('Alta a la par')).toContain('nace a la par');
    expect(row('Alta a la par')).toContain('PV en la fecha de pacto es cero');
    // H02/H15: la par solo se calcula en la fecha de inicio
    expect(row('Alta a la par')).toContain('cross currency swap sin diferencial');
    expect(row('Alta a la par')).toContain('una operación que ya empezó exige capturar la tasa o el diferencial pactados');
  });

  describe('contabilidad de coberturas', () => {
    /** Texto de la fila `label` dentro de la sección de coberturas (la etiqueta "Cambios de nocional" también existe en ciclo de vida). */
    function hedgeRow(label: string): string {
      const section = document.getElementById('meth-coberturas')!.closest('section')!;
      const term = Array.from(section.querySelectorAll('dt')).find((dt) => dt.textContent === label);
      return term?.nextElementSibling?.textContent ?? '';
    }

    it('muestra la revisión contable con el texto exacto de la banda', () => {
      renderScreen();
      expect(hedgeRow('Revisión contable')).toContain(
        'Asientos sugeridos. Metodología pendiente de revisión por un contador con experiencia en IFRS 9',
      );
      expect(hedgeRow('Revisión contable')).toContain('Nadie la ha hecho aún');
    });

    it('describe la regla del menor, el valor razonable, el reciclaje y las simplificaciones', () => {
      renderScreen();
      expect(hedgeRow('Regla del menor')).toContain('menor');
      expect(hedgeRow('Valor razonable')).toContain('tasa fija');
      expect(hedgeRow('Reciclaje')).toContain('liquidaciones');
      const simp = hedgeRow('Simplificaciones');
      expect(simp).toContain('costo de cobertura');
      expect(simp).toContain('riesgo de crédito');
      expect(simp).toContain('ajuste de base');
      expect(simp).toContain('reequilibrio');
    });

    it('declara las reglas de la regla del menor y del reciclaje tras la auditoría', () => {
      renderScreen();
      expect(hedgeRow('Regla del menor')).toContain('desde la designación');
      expect(hedgeRow('Regla del menor')).toContain('lo ya liquidado');
      const recycling = hedgeRow('Reciclaje');
      expect(recycling).toContain('flujo cubierto proxy');
      expect(recycling).toContain('misma fecha');
      expect(recycling).toContain('reserva queda en 0');
      expect(hedgeRow('Asientos sugeridos')).toContain('saldos acumulados ya redondeados');
      // H12: el residuo de redondeo va a la cuenta principal de resultados del tipo, no siempre a inefectividad
      expect(hedgeRow('Asientos sugeridos')).toContain('Resultados — cobertura de valor razonable en valor razonable');
      expect(hedgeRow('Asientos sugeridos')).not.toContain('va a resultados por inefectividad');
    });

    it('declara el componente de tasa, la presentación del cupón y que el ajuste no se amortiza', () => {
      renderScreen();
      const fv = hedgeRow('Valor razonable');
      expect(fv).toContain('componente de tasa de referencia');
      expect(fv).toContain('no por su cupón contractual');
      expect(fv).toContain('no se amortiza');
      expect(fv).toContain('no en gasto por intereses');
    });

    it('declara la reserva con respaldo, el vencimiento del instrumento antes que la partida y el devengo del ajuste', () => {
      renderScreen();
      const least = hedgeRow('Regla del menor');
      expect(least).toContain('mientras no haya parte efectiva');
      expect(least).toContain('6.5.11(a)');
      const recycling = hedgeRow('Reciclaje');
      expect(recycling).toContain('vencen juntos');
      expect(recycling).toContain('Concluida');
      expect(recycling).toContain('también queda Concluida'); // H09: concluida aunque no quede reserva
      expect(recycling).toContain('el saldo de la reserva distingue un caso del otro');
      expect(recycling).toContain('6.5.12(a)');
      const fv = hedgeRow('Valor razonable');
      expect(fv).toContain('devengo del cupón en curso');
      expect(fv).toContain('no es un valor limpio');
    });

    it('la desdesignación contrasta la causa con el estado de la operación y mide la terminación', () => {
      renderScreen();
      const ded = hedgeRow('Desdesignación');
      expect(ded).toContain('se contrasta con el estado de la operación');
      expect(ded).toContain('pago de la terminación');
      expect(hedgeRow('Liberación de la reserva')).toContain('desdesignada o concluida');
      expect(hedgeRow('Liberación de la reserva')).toContain('primera fecha de flujo');
    });

    it('la desdesignación exige una causa, mide hasta su fecha y la reserva se libera a mano', () => {
      renderScreen();
      const ded = hedgeRow('Desdesignación');
      expect(ded).toContain('exige una causa');
      expect(ded).toContain('6.5.6');
      expect(ded).toContain('se mide primero');
      const rel = hedgeRow('Liberación de la reserva');
      expect(rel).toContain('el flujo cubierto ocurrió');
      expect(rel).toContain('ya no se espera');
      expect(rel).toContain('lo congelado menos lo liberado');
    });

    it('declara el derivado fuera de mercado, los avisos del alta y la fecha de designación', () => {
      renderScreen();
      expect(hedgeRow('Derivado fuera de mercado')).toContain('fuente de inefectividad');
      expect(hedgeRow('Derivado fuera de mercado')).toContain('fin de semana');
      expect(hedgeRow('Derivado fuera de mercado')).toContain('día inhábil de México entre semana'); // H08
      const date = hedgeRow('Fecha de designación');
      expect(date).not.toContain('no es retroactiva'); // el sistema no puede garantizarlo
      expect(date).toContain('orden cronológico');
      expect(date).toContain('no puede comprobar que la documentación existiera');
      expect(date).toContain('más de un día después');
      expect(hedgeRow('Derivado fuera de mercado')).toContain('documentada más de un día después');
      expect(hedgeRow('Efectividad prospectiva')).toContain('sentido');
      expect(hedgeRow('Efectividad prospectiva')).not.toContain('índice o moneda'); // H11: la moneda no es un término
    });

    it('declara que la razón de cobertura capturada es informativa y que el alta avisa si difiere (H07)', () => {
      renderScreen();
      const ratio = hedgeRow('Razón de cobertura');
      expect(ratio).toContain('fracción designada del instrumento completo contra la partida completa');
      expect(ratio).toContain('es informativa');
      expect(ratio).toContain('más de 1 %');
      expect(hedgeRow('Derivado fuera de mercado')).toContain('razón de cobertura que difiere de la de los nocionales');
    });

    it('ya no deja fuera de alcance la designación de componentes de riesgo', () => {
      renderScreen();
      expect(hedgeRow('Fuera de alcance')).not.toContain('componentes de riesgo');
      expect(hedgeRow('Fuera de alcance')).toContain('libro mayor');
    });

    it('incluye las filas de cambios de nocional y derivado hipotético', () => {
      renderScreen();
      expect(hedgeRow('Cambios de nocional')).toContain('nocional vigente');
      expect(hedgeRow('Derivado hipotético')).toContain('swap a la par');
    });
  });

  // --- corte 6: pruebas del grupo de riesgo avanzado ---
  describe('riesgo avanzado (corte 6)', () => {
    function riskRow(label: string): string {
      const section = document.getElementById('meth-riesgo-avanzado')!.closest('section')!;
      const term = Array.from(section.querySelectorAll('dt')).find((dt) => dt.textContent === label);
      return term?.nextElementSibling?.textContent ?? '';
    }

    it('describe la cascada, el residuo y el VaR histórico como sensibilidades', () => {
      renderScreen();
      expect(riskRow('Residuo')).toContain('orden');
      // H03: el residuo es cero por construcción y lo no atribuido cae en Eventos
      expect(riskRow('Residuo')).toContain('cero por construcción');
      expect(riskRow('Residuo')).toContain('Eventos es el componente de cierre');
      expect(riskRow('Residuo')).not.toContain('Por qué no es exactamente cero');
      expect(riskRow('VaR histórico')).toContain('sensibilidades');
      // H04: convención de cuantil y de déficit esperado
      expect(riskRow('VaR histórico')).toContain('k-ésima peor pérdida');
      expect(riskRow('VaR histórico')).toContain('⌈W·(1 − α)⌉');
      expect(riskRow('Déficit esperado')).toContain('incluida la del propio VaR');
      expect(riskRow('Déficit esperado')).not.toContain('más allá del VaR');
    });

    it('declara la semilla de la historia sintética y el CVA informativo', () => {
      renderScreen();
      expect(riskRow('Historia sintética de MX-DEMO')).toContain('20261110');
      expect(riskRow('CVA informativo')).toContain('no entra al PV');
      expect(riskRow('Coherencia con la valuación')).toContain('PV del desk');
      expect(riskRow('Coherencia con la valuación')).toContain('términos envejecidos');
      expect(riskRow('Coherencia con la valuación')).toContain('cross currency');
      for (const stale of ['tasa fija efectiva', 'pagos diarios', 'escalón en el primer mes', '86 mil']) {
        expect(riskRow('Coherencia con la valuación'), stale).not.toContain(stale);
      }
      expect(riskRow('Crédito y XVA')).toContain('sección XVA');
      expect(riskRow('Crédito y XVA')).not.toContain('500 trayectorias');
    });

    it('ya no tiene las filas de crédito del escalón: el XVA las reemplaza', () => {
      renderScreen();
      const labels = Array.from(document.querySelectorAll('dt')).map((dt) => dt.textContent);
      expect(labels).not.toContain('Exposición y CVA');
      expect(labels).not.toContain('Supuestos de crédito');
      expect(labels).not.toContain('Alcance del crédito');
    });

    it('lista los escenarios históricos con sus choques y deja fuera de alcance el VaR completo', () => {
      renderScreen();
      expect(riskRow('Escenarios históricos')).toContain('Marzo 2020');
      expect(riskRow('Escenarios históricos')).toContain('+35 %');
      expect(riskRow('Fuera de alcance')).toContain('VaR por revaluación completa');
      expect(riskRow('Fuera de alcance')).not.toContain('DVA');
    });

    it('"Límites de este corte" ya no dice "Sin XVA": el CVA informativo existe', () => {
      renderScreen();
      const term = Array.from(document.querySelectorAll('dt')).filter((dt) => dt.textContent === 'Alcance').pop();
      const text = term?.nextElementSibling?.textContent ?? '';
      expect(text).toContain('CVA informativo');
      expect(text).not.toContain('Sin XVA');
    });
  });
  // --- fin corte 6 ---
  // corte 9: sección XVA
  describe('XVA (corte 9)', () => {
    function xvaRow(label: string): string {
      const section = document.getElementById('meth-xva')!.closest('section')!;
      const term = Array.from(section.querySelectorAll('dt')).find((dt) => dt.textContent === label);
      return term?.nextElementSibling?.textContent ?? '';
    }

    it('tiene el encabezado XVA con sus filas', () => {
      renderScreen();
      expect(screen.getByRole('heading', { name: 'XVA' })).toBeTruthy();
      for (const label of [
        'Modelo y medida',
        'Parámetros del XVA',
        'Definiciones',
        'Malla de integración',
        'XVA incremental',
        'Curvas de crédito',
        'Convenciones del CDS',
        'Límites del XVA',
      ]) {
        expect(xvaRow(label), label).not.toBe('');
      }
    });

    it('declara el modelo, la medida y la deriva quanto', () => {
      renderScreen();
      expect(xvaRow('Modelo y medida')).toContain('Hull-White');
      expect(xvaRow('Modelo y medida')).toContain('riesgo neutral MXN');
      expect(xvaRow('Modelo y medida')).toContain('quanto');
      expect(xvaRow('Modelo y medida')).toContain('semilla fijas');
      // H22: solo el IRS TIIE-F cambia de curva con el colateral
      expect(xvaRow('Modelo y medida')).toContain('Solo el IRS TIIE-F cambia de curva con el colateral');
      expect(xvaRow('Modelo y medida')).toContain('el IRS SOFR descuenta siempre con SOFR');
      expect(xvaRow('Modelo y medida')).not.toContain('Cada operación se descuenta con la curva de su contraparte');
    });

    it('distingue parámetros de datos de los supuestos', () => {
      renderScreen();
      expect(xvaRow('Parámetros del XVA')).toContain('Supuestos');
      expect(xvaRow('Parámetros del XVA')).toContain('Correlaciones');
    });

    it('define CVA, DVA y FVA y el perfil que se compara con límites', () => {
      renderScreen();
      expect(xvaRow('Definiciones')).toContain('CVA');
      expect(xvaRow('Definiciones')).toContain('DVA');
      expect(xvaRow('Definiciones')).toContain('FVA');
      expect(xvaRow('Definiciones')).toContain('sin descontar');
    });

    it('H21: declara la malla de integración y que el perfil mostrado es mensual', () => {
      renderScreen();
      const row = xvaRow('Malla de integración');
      expect(row).toContain('integran sobre una malla más fina que el perfil que se muestra (mensual)');
      expect(row).toContain('cada fecha de pago');
      expect(row).toContain('el día anterior a cada una');
      expect(row).toContain('extremo derecho');
      expect(row).toContain('CVA difiere menos de 0.5 %');
      expect(row).toContain('una operación que vence antes de la primera fecha mensual daba CVA cero');
      // el texto del modelo ya no dice «malla diaria» a secas: simula por días, integra en otra malla
      expect(xvaRow('Modelo y medida')).toContain('Simulación diaria');
      expect(xvaRow('Modelo y medida')).not.toContain('Malla diaria');
      expect(xvaRow('Definiciones')).toContain('sumas sobre la malla de integración');
    });

    it('T6: la fila de sensibilidades declara adjunta, unidades, costo y límites', () => {
      renderScreen();
      const row = xvaRow('Sensibilidades del XVA');
      expect(row).toContain('adjunta');
      expect(row).toContain('MXN por pb');
      expect(row).toContain('1 % del spot');
      expect(row).toContain('punto de volatilidad');
      expect(row).toContain('mismas trayectorias, malla y semilla');
      expect(row).toContain('como máximo 2 hilos');
      expect(row).toContain('decenas de segundos');
      expect(row).toContain('2 × número de insumos');
      // H25: el costo dice la verdad en los dos sentidos y de qué compilación sale
      expect(row).toContain('a igual número de hilos');
      expect(row).toContain('unas 7 a 9 valuaciones');
      expect(row).toContain('de 15 a 23 veces el tiempo de una valuación');
      expect(row).toContain('unas 5 veces más barata');
      expect(row).toContain('la valuación en todos los hilos');
      expect(row).toContain('compilación de depuración (Debug)');
      // parcial y total, y los límites que se declaran
      expect(row).toContain('la total recalibra MXN-USD');
      expect(row).toContain('signo contrario');
      expect(row).toContain('En ninguna se recalibran las curvas de crédito');
      expect(row).toContain('no se informa su error estándar');
      expect(row).toContain('vegas de Hull-White son mucho más ruidosas que el CVA');
      expect(row).toContain('volatilidad exactamente cero su sensibilidad sale cero');
      expect(row).toContain('AGPL-3.0');
      expect(row).toContain('QF_WITH_XAD=OFF');
    });

    it('explica el incremental como diferencia con y sin la operación', () => {
      renderScreen();
      expect(xvaRow('XVA incremental')).toContain('con y sin');
      expect(xvaRow('XVA incremental')).toContain('mismas trayectorias');
    });

    it('declara que el calculador de CVA anterior se retiró y por qué causas', () => {
      renderScreen();
      const row = xvaRow('Motor anterior retirado');
      expect(row).toContain('se retiraron de la biblioteca C++');
      expect(row).toContain('valuaban mal los swaps entre fechas de pago');
      expect(row).toContain('no descontaban la exposición a hoy');
      expect(row).toContain('simulaban la tasa corta con sesgo');
      expect(row).toContain('11.49 pb');
      expect(row).toContain('curva con pendiente');
      expect(row).not.toContain('+7 %');
    });

    it('declara que las curvas de crédito son sintéticas y su método', () => {
      renderScreen();
      expect(xvaRow('Curvas de crédito')).toContain('Sintéticas');
      expect(xvaRow('Curvas de crédito')).toContain('no son datos de mercado');
      expect(xvaRow('Curvas de crédito')).toContain('Bootstrap');
      expect(xvaRow('Curvas de crédito')).toContain('CDS');
    });

    it('declara las convenciones simplificadas del CDS', () => {
      renderScreen();
      const row = xvaRow('Convenciones del CDS');
      expect(row).toContain('trimestrales');
      expect(row).toContain('round(k·365/4)');
      expect(row).toContain('sin fechas IMM');
      expect(row).toContain('calendario');
      expect(row).toContain('ACT/360');
      expect(row).toContain('mitad de periodo');
      expect(row).toContain('prima devengada');
    });

    it('declara los límites: wrong-way, base determinista, productos excluidos y error de MC', () => {
      renderScreen();
      expect(xvaRow('Límites del XVA')).toContain('wrong-way');
      expect(xvaRow('Límites del XVA')).toContain('Base de cross currency determinista');
      expect(xvaRow('Límites del XVA')).toContain('opciones');
      expect(xvaRow('Límites del XVA')).toContain('error estándar del CVA');
    });
  });
  // fin corte 9
  // corte 7
  describe('validación contra QuantLib', () => {
    it('da las tolerancias y la regla de curvas idénticas', () => {
      renderScreen();
      expect(row('Tolerancias')).not.toContain('5e-4'); // H05: cap/floor y swaption bajaron a 1e-6
      expect(row('Tolerancias')).toContain('caps/floors y swaptions con Hull-White 1e-6');
      expect(row('Tolerancias')).toContain('1e-8');
      expect(row('Curvas idénticas')).toContain('lineal en tasa cero');
    });

    it('declara qué no se compara', () => {
      renderScreen();
      expect(row('Qué no se compara')).toContain('VaR');
      expect(row('Qué no se compara')).toContain('contabilidad de coberturas');
    });

    it('declara también los límites de la validación (H06): bootstrap, superficie, xccy, MXN-USD, calendarios y extrapolación', () => {
      renderScreen();
      const text = row('Qué no se compara');
      for (const limit of ['bootstrap', 'superficie de volatilidad', 'cross currency swap', 'MXN-USD', 'calendarios', 'extrapolación']) {
        expect(text).toContain(limit);
      }
    });

    it('enlaza la pantalla Validación', () => {
      renderScreen();
      expect(screen.getByRole('link', { name: 'pantalla Validación' }).getAttribute('href')).toBe(
        '/validacion',
      );
    });
  });
  // fin corte 7
  describe('exóticos de FX', () => {
    /** Texto de la fila `label` de la sección «Exóticos de FX». */
    const exo = (label: string) => {
      const section = screen.getByRole('region', { name: 'Exóticos de FX' });
      return within(section).getByText(label, { selector: 'dt' }).nextElementSibling?.textContent ?? '';
    };

    it('el efecto de la sonrisa se lee contra la referencia analítica plana, sin un ajuste aparte', () => {
      const { container } = renderScreen();
      expect(exo('Modelos')).toContain('comparando el valor (± error estándar) con la referencia analítica plana');
      expect(container.textContent).not.toContain('Ajuste por sonrisa');
    });

    it('declara el reprecio de vainillas con sonrisa, los corredores anchos y la vigilancia del double', () => {
      renderScreen();
      const text = exo('Límites');
      expect(text).toContain('vainillas');
      expect(text).toContain('−0.22 a 1 año');
      expect(text).toContain('la fórmula cerrada no converge');
      expect(text).toContain('el método analítico responde con error');
      expect(text).toContain('10 pasos');
      expect(text).toContain('σ√T');
    });

    it('declara la tabla de volatilidad local con su diferencia medida y el choque acotado de la delta', () => {
      renderScreen();
      expect(exo('Modelos')).toContain('161 strikes');
      expect(exo('Modelos')).toContain('0.03 % del pago');
      expect(exo('Modelos')).not.toContain('0.3–0.8');
      expect(exo('Error de Monte Carlo')).toContain('mitad de la distancia a la barrera más cercana');
    });
  });
});
