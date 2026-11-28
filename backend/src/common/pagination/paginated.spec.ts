import { paginated } from './paginated.js';

describe('paginated', () => {
  it('arma { data, meta } con la página, el límite y el total', () => {
    expect(paginated(['a', 'b'], { page: 2, limit: 10 }, 12)).toEqual({
      data: ['a', 'b'],
      meta: { page: 2, limit: 10, total: 12 },
    });
  });
});
