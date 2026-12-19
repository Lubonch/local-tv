import { ComponentFixture, TestBed } from '@angular/core/testing';
import { provideZonelessChangeDetection } from '@angular/core';
import {
  ChannelGridComponent,
  ChannelGridItem,
  cleanChannelTitle,
  formatChannelNumber
} from './channel-grid';

describe('ChannelGridComponent', () => {
  let fixture: ComponentFixture<ChannelGridComponent>;
  let component: ChannelGridComponent;

  const channels: ChannelGridItem[] = [
    { index: 0, channelNumber: 1, name: 'uno.mp4', title: 'uno', isCurrent: false },
    { index: 1, channelNumber: 2, name: 'dos.mkv', title: 'dos', isCurrent: true },
    { index: 2, channelNumber: 3, name: 'tres.webm', title: 'tres', isCurrent: false }
  ];

  beforeEach(async () => {
    jasmine.clock().install();
    await TestBed.configureTestingModule({
      imports: [ChannelGridComponent],
      providers: [provideZonelessChangeDetection()]
    }).compileComponents();

    fixture = TestBed.createComponent(ChannelGridComponent);
    component = fixture.componentInstance;
    component.channels = channels;
    fixture.detectChanges();
    jasmine.clock().tick(0);
  });

  afterEach(() => {
    fixture.destroy();
    jasmine.clock().uninstall();
  });

  it('exposes title helpers for channel numbers and clean names', () => {
    expect(formatChannelNumber(1)).toBe('01');
    expect(formatChannelNumber(12)).toBe('12');
    expect(cleanChannelTitle('Mi.Pelicula.2020.mp4')).toBe('Mi.Pelicula.2020');
    expect(cleanChannelTitle('Serie.S01E01.mkv')).toBe('Serie.S01E01');
    expect(cleanChannelTitle('sin_extension')).toBe('sin_extension');
    expect(cleanChannelTitle('  con espacios .webm  ')).toBe('con espacios');
  });

  it('renders every channel with its number and highlights the current one', () => {
    const options = fixture.nativeElement.querySelectorAll('.grid-option') as NodeListOf<HTMLElement>;

    expect(fixture.nativeElement.querySelector('.grid-eyebrow')?.textContent).toContain('GRILLA');
    expect(fixture.nativeElement.querySelector('.grid-title')?.textContent).toContain('CANALES');
    expect(options.length).toBe(3);
    expect(options[0].querySelector('.channel-number')?.textContent).toContain('CANAL 01');
    expect(options[1].querySelector('.channel-number')?.textContent).toContain('CANAL 02');
    expect(options[1].querySelector('.channel-name')?.textContent).toContain('dos');
    expect(options[1].getAttribute('aria-selected')).toBe('true');
    expect(options[1].getAttribute('aria-current')).toBe('true');
    expect(options[1].classList.contains('current')).toBeTrue();
    expect(options[1].querySelector('.onair-tag')?.textContent).toContain('ON AIR');
    expect(options[0].getAttribute('aria-selected')).toBe('false');
    expect(options[0].querySelector('.onair-tag')).toBeNull();
  });

  it('emits the selected channel on click', () => {
    const selectedSpy = spyOn(component.channelSelected, 'emit');
    const options = fixture.nativeElement.querySelectorAll('.grid-option') as NodeListOf<HTMLButtonElement>;

    options[2].click();

    expect(selectedSpy).toHaveBeenCalledOnceWith(2);
  });

  it('closes from the close button and the backdrop', () => {
    const closedSpy = spyOn(component.closed, 'emit');

    (fixture.nativeElement.querySelector('.grid-close') as HTMLButtonElement).click();
    (fixture.nativeElement.querySelector('.grid-backdrop') as HTMLElement).click();

    expect(closedSpy).toHaveBeenCalledTimes(2);
  });

  it('navigates with arrows, Home and End and closes with Escape', () => {
    const closedSpy = spyOn(component.closed, 'emit');
    const options = Array.from(
      fixture.nativeElement.querySelectorAll('.grid-option') as NodeListOf<HTMLButtonElement>
    );

    expect(document.activeElement).toBe(options[1]);

    options[1].dispatchEvent(new KeyboardEvent('keydown', { key: 'ArrowDown', bubbles: true }));
    expect(document.activeElement).toBe(options[2]);

    options[2].dispatchEvent(new KeyboardEvent('keydown', { key: 'Home', bubbles: true }));
    expect(document.activeElement).toBe(options[0]);

    options[0].dispatchEvent(new KeyboardEvent('keydown', { key: 'End', bubbles: true }));
    expect(document.activeElement).toBe(options[2]);

    options[2].dispatchEvent(new KeyboardEvent('keydown', { key: 'ArrowUp', bubbles: true }));
    expect(document.activeElement).toBe(options[1]);

    const escape = new KeyboardEvent('keydown', { key: 'Escape', bubbles: true, cancelable: true });
    options[1].dispatchEvent(escape);
    expect(escape.defaultPrevented).toBeTrue();
    expect(closedSpy).toHaveBeenCalled();
  });
});
